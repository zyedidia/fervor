#pragma once

#include "core.h"

#include <any>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>

namespace fervor
{
namespace thread
{

// Thrown in threads that are still running when the engine shuts down, by
// functions that wait. It ends the thread without reporting an error. This does
// not derive from std::exception, so that handlers for errors do not catch it.
// Destructors must not call these functions in threads.
struct FERVOR_API Interrupted
{
};

// A queue for sending values between threads. Values can have any type that can
// be copied. C strings are sent as std::string.
class FERVOR_API Channel : public Object
{
	template <typename T>
	using IfCString = std::enable_if_t<std::is_same_v<std::decay_t<const T>, const char *>>;

public:
	// Returns an identifier for hasRead.
	uint64_t push(std::any value);
	template <typename T, typename = IfCString<T>>
	uint64_t push(const T &value) { return push(std::any(std::string(value))); }
	// Pushes a value and waits until it is read. The version with a timeout in
	// seconds returns whether that happened in time.
	void supply(std::any value);
	template <typename T, typename = IfCString<T>>
	void supply(const T &value) { supply(std::any(std::string(value))); }
	bool supply(std::any value, double timeout);
	template <typename T, typename = IfCString<T>>
	bool supply(const T &value, double timeout) { return supply(std::any(std::string(value)), timeout); }

	// Returns nothing if the channel is empty.
	std::optional<std::any> pop();
	std::optional<std::any> peek() const;
	// Waits for a value.
	std::any demand();
	std::optional<std::any> demand(double timeout);

	// Removes a value of a specific type. Throws std::bad_any_cast if the value
	// has another type.
	template <typename T>
	std::optional<T> pop()
	{
		std::optional<std::any> value = pop();
		if (!value)
			return {};
		return std::any_cast<T>(std::move(*value));
	}

	template <typename T>
	T demand()
	{
		return std::any_cast<T>(demand());
	}

	int getCount() const;
	bool hasRead(uint64_t id) const;
	void clear();
	// Calls a function while other threads cannot access the channel.
	void performAtomic(const std::function<void()> &function);
};

// Graphics and window functions can only be used in the main thread. The engine
// waits for all threads when it shuts down, after destroying the game. The
// destructor of the game has to wait for threads that use its members, or that
// have work to finish. Threads are not interrupted before that, so the game has
// to tell them to end.
class FERVOR_API Thread : public Object
{
public:
	// Returns false if the thread is already running.
	bool start();
	void wait();
	bool isRunning() const;
	// Returns the message of the exception that ended the thread, if any. The
	// same message is sent to Game::threadError.
	std::string getError() const;
};

// Returns false on the web unless the engine was built with thread support.
FERVOR_API bool isSupported();
// Returns whether the engine is waiting for the threads to end. Threads that do
// not use channels or timer::sleep have to check this.
FERVOR_API bool isStopping();
FERVOR_API Thread newThread(const std::function<void()> &function, const std::string &name = "");
FERVOR_API Channel newChannel();
// Returns the same channel for the same name in every thread.
FERVOR_API Channel getChannel(const std::string &name);

}
}
