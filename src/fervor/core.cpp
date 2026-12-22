#include "internal.h"

#include "common/version.h"

#include <atomic>
#include <mutex>

namespace fervor
{

// The copies of a handle share a reference to the object. All of the references
// are in a list, so that the engine can release the objects when it shuts down.
struct Object::Reference
{
	std::atomic<love::Object *> object;
	std::atomic<int> count;
	Reference *previous;
	Reference *next;

	struct List
	{
		std::mutex mutex;
		Reference *first = nullptr;
	};

	// The list is never destroyed, because global handles could outlive it.
	static List &getList()
	{
		static auto list = new List();
		return *list;
	}

	// Removes the reference from the list and returns the object that has to be
	// released, if any. The list has to be locked.
	love::Object *unlink()
	{
		love::Object *o = object.exchange(nullptr);
		if (!o)
			return nullptr;
		if (previous)
			previous->next = next;
		else
			getList().first = next;
		if (next)
			next->previous = previous;
		return o;
	}
};

love::Object *Access::get(const Object &handle)
{
	return handle.reference ? handle.reference->object.load() : nullptr;
}

void Access::set(Object &handle, love::Object *object)
{
	if (!object)
		return;
	auto &list = Object::Reference::getList();
	std::lock_guard<std::mutex> lock(list.mutex);
	handle.reference = new Object::Reference{{object}, {1}, nullptr, list.first};
	if (list.first)
		list.first->previous = handle.reference;
	list.first = handle.reference;
}

bool Access::releaseAll()
{
	bool released = false;
	auto &list = Object::Reference::getList();
	while (true)
	{
		love::Object *object;
		{
			std::lock_guard<std::mutex> lock(list.mutex);
			if (!list.first)
				return released;
			object = list.first->unlink();
		}
		// This can create and destroy other handles.
		object->release();
		released = true;
	}
}

Exception::~Exception()
{
}

Object::Object(const Object &other)
	: reference(other.reference)
{
	if (reference)
		reference->count.fetch_add(1, std::memory_order_relaxed);
}

Object::~Object()
{
	if (!reference || reference->count.fetch_sub(1, std::memory_order_acq_rel) != 1)
		return;
	love::Object *object;
	{
		std::lock_guard<std::mutex> lock(Reference::getList().mutex);
		object = reference->unlink();
	}
	delete reference;
	if (object)
		object->release();
}

Object::operator bool() const
{
	return Access::get(*this) != nullptr;
}

bool Object::operator==(const Object &other) const
{
	return Access::get(*this) == Access::get(other);
}

Version getVersion()
{
	return {FERVOR_VERSION_MAJOR, FERVOR_VERSION_MINOR, FERVOR_VERSION_PATCH};
}

Version getLoveVersion()
{
	return {love::VERSION_MAJOR, love::VERSION_MINOR, love::VERSION_REV};
}

}
