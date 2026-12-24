#pragma once

// This defines the macros for each platform.
#include "common/config.h"

#include "fervor/core.h"
#include "fervor/filesystem.h"
#include "fervor/math.h"

#include "common/Color.h"
#include "common/Data.h"
#include "common/Exception.h"
#include "common/Matrix.h"
#include "common/Module.h"
#include "common/Object.h"
#include "common/Vector.h"
#include "filesystem/File.h"

namespace fervor
{

// Gives the implementation access to the objects behind handles.
struct Access
{
	static love::Object *get(const Object &handle);
	// Makes an empty handle refer to an object and take over its reference.
	static void set(Object &handle, love::Object *object);
	// Empties every handle and releases the objects. Returns false if there were
	// none.
	static bool releaseAll();

	template <typename H>
	static H make(love::Object *object)
	{
		H handle;
		set(handle, object);
		return handle;
	}
};


// Creates a handle that takes over an existing reference.
template <typename H>
H adopt(love::Object *object)
{
	return Access::make<H>(object);
}

// Creates a handle with a new reference.
template <typename H>
H wrap(love::Object *object)
{
	if (object)
		object->retain();
	return Access::make<H>(object);
}

template <typename H, typename T>
std::vector<H> wrapAll(const std::vector<T> &objects)
{
	std::vector<H> handles;
	handles.reserve(objects.size());
	for (const T &object : objects)
		handles.push_back(wrap<H>(object));
	return handles;
}

// Returns the object behind a handle, or null if the handle is empty.
template <typename T>
T *getOptional(const Object &handle)
{
	return static_cast<T *>(Access::get(handle));
}

template <typename T>
T *get(const Object &handle)
{
	T *object = getOptional<T>(handle);
	if (!object)
		throw love::Exception("Attempt to use an empty %s handle.", T::type.getName());
	return object;
}

// Returns the object behind a file, which is opened for reading if necessary.
love::filesystem::File *getReadable(const filesystem::File &file);

template <typename T, typename H>
std::vector<T *> getAll(const std::vector<H> &handles)
{
	std::vector<T *> objects;
	objects.reserve(handles.size());
	for (const H &handle : handles)
		objects.push_back(get<T>(handle));
	return objects;
}

template <typename T>
T *getModule(love::Module::ModuleType type, const char *name)
{
	T *module = love::Module::getInstance<T>(type);
	if (!module)
		throw love::Exception("The %s module is not available.", name);
	return module;
}

// Public enums have the same values as the ones they stand for.
template <typename To, typename From>
constexpr To convert(From value)
{
	return static_cast<To>(static_cast<int>(value));
}

template <typename To, typename From>
std::vector<To> convertAll(const std::vector<From> &values)
{
	std::vector<To> result;
	result.reserve(values.size());
	for (From value : values)
		result.push_back(convert<To>(value));
	return result;
}

// These convert enums whose values are the indices of names, counted from the first
// value.
template <typename E, size_t N>
const char *getName(const char *const (&names)[N], E value, int first = 0)
{
	int index = static_cast<int>(value) - first;
	return index >= 0 && index < (int) N ? names[index] : "unknown";
}

template <typename E, size_t N>
bool findName(const char *const (&names)[N], const std::string &name, E &value, int first = 0)
{
	for (size_t i = 0; i < N; i++)
	{
		if (name == names[i])
		{
			value = static_cast<E>(first + (int) i);
			return true;
		}
	}
	return false;
}

namespace timer
{

// Adds time that passed to the time until the next tick.
void addTickTime(double time);
// Returns whether it is time for a tick, and starts it.
bool startTick();
double getTimeUntilTick();

}

namespace steam
{

void update();
void stop();

}

namespace sessions
{

// Handles an event of Steam, whose data depends on the type.
void handleCallback(int type, const void *data);
// Handles the result of a function of Steam. The data is null if it failed.
void handleResult(uint64_t call, const void *data);
void update();
void stop();

}

namespace thread
{

// The longest time in seconds that threads wait between checks for whether they
// should end.
constexpr double INTERRUPT_INTERVAL = 0.05;

// Returns whether the current thread was started by the engine.
bool isInterruptible();
// Throws Interrupted in threads that should end.
void checkInterrupted();
// Ends all threads and waits for them. Returns false if there were none.
bool stopThreads();

}

inline love::Vector2 toLove(Vec2 v) { return love::Vector2(v.x, v.y); }
inline Vec2 fromLove(const love::Vector2 &v) { return {v.x, v.y}; }
inline love::Colorf toLove(const Color &c) { return love::Colorf(c.r, c.g, c.b, c.a); }
inline Color fromLove(const love::Colorf &c) { return Color(c.r, c.g, c.b, c.a); }
inline love::Matrix4 toLove(const math::Transform &t) { return love::Matrix4(t.getElements()); }

static_assert(sizeof(Vec2) == sizeof(love::Vector2));

inline std::vector<love::Vector2> toLove(const std::vector<Vec2> &points)
{
	auto data = reinterpret_cast<const love::Vector2 *>(points.data());
	return std::vector<love::Vector2>(data, data + points.size());
}

inline std::vector<Vec2> fromLove(const std::vector<love::Vector2> &points)
{
	auto data = reinterpret_cast<const Vec2 *>(points.data());
	return std::vector<Vec2>(data, data + points.size());
}

inline std::string toString(const love::Data *data)
{
	return std::string((const char *) data->getData(), data->getSize());
}

}
