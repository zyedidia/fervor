#include "internal.h"

#include "fervor/event.h"
#include "fervor/thread.h"

#include "thread/Channel.h"
#include "thread/ThreadModule.h"
#include "thread/threads.h"
#include "timer/Timer.h"

#include "common/delay.h"

#include <algorithm>
#include <atomic>
#include <limits>
#include <mutex>
#include <vector>

namespace fervor
{
namespace thread
{

using LoveChannel = love::thread::Channel;

// Holds a value of any type in a channel.
class AnyObject : public love::Object
{
public:
	static love::Type type;

	AnyObject(std::any value) : value(std::move(value)) {}

	const std::any value;
};

love::Type AnyObject::type("AnyObject", &love::Object::type);

static std::atomic<bool> stopping(false);
static thread_local const love::Object *currentThread = nullptr;

class ThreadObject : public love::thread::Threadable
{
public:
	static love::Type type;

	ThreadObject(const std::function<void()> &function, const std::string &name)
		: function(function)
	{
		threadName = name;
	}

	void threadFunction() override
	{
		currentThread = this;
		setError("");
		try
		{
			function();
		}
		catch (const Interrupted &)
		{
		}
		catch (const std::exception &e)
		{
			reportError(e.what());
		}
		catch (...)
		{
			reportError("Unknown exception");
		}
	}

	std::string getError() const
	{
		love::thread::Lock lock(mutex);
		return error;
	}

private:
	void reportError(const std::string &message)
	{
		setError(message);
		if (love::Module::getInstance<love::Module>(love::Module::M_EVENT))
			event::push(event::ThreadError{wrap<Thread>(this), message});
	}

	void setError(const std::string &message)
	{
		love::thread::Lock lock(mutex);
		error = message;
	}

	std::function<void()> function;
	std::string error;
	love::thread::MutexRef mutex;
};

love::Type ThreadObject::type("Thread", &love::thread::Threadable::type);

static std::mutex startedMutex;
static std::vector<love::StrongRef<ThreadObject>> startedThreads;

bool isInterruptible() { return currentThread != nullptr; }

void checkInterrupted()
{
	if (isInterruptible() && stopping)
		throw Interrupted();
}

bool stopThreads()
{
	bool stopped = false;
	stopping = true;
	while (true)
	{
		std::vector<love::StrongRef<ThreadObject>> threads;
		{
			std::lock_guard<std::mutex> lock(startedMutex);
			threads.swap(startedThreads);
		}
		if (threads.empty())
			break;
		// Threads can wait for each other, and only one may join each of them.
		for (ThreadObject *thread : threads)
		{
			while (thread->isRunning())
				love::sleep(1);
		}
		for (ThreadObject *thread : threads)
			thread->wait();
		stopped = true;
	}
	stopping = false;
	return stopped;
}

// Calls a function that waits for a limited time until it succeeds.
template <typename Wait>
static bool waitFor(double timeout, Wait wait)
{
	double end = love::timer::Timer::getTime() + timeout;
	while (timeout >= 0)
	{
		// This comes first because threads could always have something to read.
		checkInterrupted();
		if (wait(std::min(timeout, INTERRUPT_INTERVAL)))
			return true;
		timeout = end - love::timer::Timer::getTime();
	}
	return false;
}

static love::thread::ThreadModule *instance()
{
	return getModule<love::thread::ThreadModule>(love::Module::M_THREAD, "thread");
}

static LoveChannel *channel(const Channel &channel)
{
	return get<LoveChannel>(channel);
}

static love::Variant toVariant(std::any value)
{
	love::StrongRef<AnyObject> object(new AnyObject(std::move(value)), love::Acquire::NORETAIN);
	return love::Variant(&AnyObject::type, object);
}

static std::any fromVariant(const love::Variant &variant)
{
	return static_cast<AnyObject *>(variant.getData().objectproxy.object)->value;
}

uint64_t Channel::push(std::any value) { return channel(*this)->push(toVariant(std::move(value))); }
void Channel::supply(std::any value) { supply(std::move(value), std::numeric_limits<double>::infinity()); }

bool Channel::supply(std::any value, double timeout)
{
	checkInterrupted();
	// The handle can be destroyed while waiting.
	love::StrongRef<LoveChannel> c(channel(*this));
	uint64_t id = c->push(toVariant(std::move(value)));
	return waitFor(timeout, [&](double t) { return c->waitForRead(id, t); });
}

std::optional<std::any> Channel::pop()
{
	love::Variant variant;
	if (!channel(*this)->pop(&variant))
		return {};
	return std::optional<std::any>(std::in_place, fromVariant(variant));
}

std::optional<std::any> Channel::peek() const
{
	love::Variant variant;
	if (!channel(*this)->peek(&variant))
		return {};
	return std::optional<std::any>(std::in_place, fromVariant(variant));
}

std::any Channel::demand()
{
	return *demand(std::numeric_limits<double>::infinity());
}

std::optional<std::any> Channel::demand(double timeout)
{
	love::StrongRef<LoveChannel> c(channel(*this));
	love::Variant variant;
	if (!waitFor(timeout, [&](double t) { return c->demand(&variant, t); }))
		return {};
	return std::optional<std::any>(std::in_place, fromVariant(variant));
}

int Channel::getCount() const { return channel(*this)->getCount(); }
bool Channel::hasRead(uint64_t id) const { return channel(*this)->hasRead(id); }
void Channel::clear() { channel(*this)->clear(); }

void Channel::performAtomic(const std::function<void()> &function)
{
	struct Lock
	{
		love::StrongRef<LoveChannel> channel;
		Lock(LoveChannel *channel) : channel(channel) { channel->lockMutex(); }
		~Lock() { channel->unlockMutex(); }
	} lock(channel(*this));
	function();
}

bool isSupported()
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
	return false;
#else
	return true;
#endif
}

bool Thread::start()
{
	if (!isSupported())
		throw love::Exception("This build of the engine does not support threads.");
	checkInterrupted();

	auto thread = get<ThreadObject>(*this);
	// Destroying a thread object can run other code, so it happens at the end.
	std::vector<love::StrongRef<ThreadObject>> finished;
	std::lock_guard<std::mutex> lock(startedMutex);
	auto it = std::partition(startedThreads.begin(), startedThreads.end(), [](const auto &t) { return t->isRunning(); });
	finished.assign(it, startedThreads.end());
	startedThreads.erase(it, startedThreads.end());
	if (!thread->start())
		return false;
	startedThreads.emplace_back(thread);
	return true;
}

bool isStopping() { return stopping; }

void Thread::wait()
{
	love::StrongRef<ThreadObject> thread(get<ThreadObject>(*this));
	if (currentThread == thread.get())
		throw love::Exception("A thread cannot wait for itself.");
	thread->wait();
}
bool Thread::isRunning() const { return get<ThreadObject>(*this)->isRunning(); }
std::string Thread::getError() const { return get<ThreadObject>(*this)->getError(); }

Thread newThread(const std::function<void()> &function, const std::string &name)
{
	return adopt<Thread>(new ThreadObject(function, name));
}

Channel newChannel() { return adopt<Channel>(new LoveChannel()); }
Channel getChannel(const std::string &name) { return wrap<Channel>(instance()->getChannel(name)); }

}
}
