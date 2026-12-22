#include "../internal.h"

#include "network.h"

#include <map>
#include <mutex>

namespace fervor
{
namespace network
{

namespace
{

// The two directions between a client and a server, which can be in different
// threads.
struct Pipe
{
	std::mutex mutex;
	std::vector<Message> toServer, toClient;
	bool serverClosed = false, clientClosed = false;
};

struct Acceptor
{
	std::mutex mutex;
	std::vector<std::shared_ptr<Pipe>> waiting;
};

struct Acceptors
{
	std::mutex mutex;
	std::map<std::string, std::weak_ptr<Acceptor>> map;
};

Acceptors &getAcceptors()
{
	static Acceptors acceptors;
	return acceptors;
}

// Reads one direction of a pipe. Returns false if the other side is closed and
// everything was read.
bool readPipe(Pipe &pipe, std::vector<Message> Pipe::*direction, bool Pipe::*closed, ConnectionId id, Transport::Handler &handler)
{
	std::vector<Message> packets;
	bool isClosed;
	{
		std::lock_guard<std::mutex> lock(pipe.mutex);
		packets.swap(pipe.*direction);
		isClosed = pipe.*closed;
	}
	for (const Message &packet : packets)
		handler.received(id, packet.data(), packet.size());
	if (isClosed)
		handler.disconnected(id, "The connection was closed.");
	return !isClosed;
}

void writePipe(Pipe &pipe, std::vector<Message> Pipe::*direction, const void *data, size_t size)
{
	auto bytes = static_cast<const uint8_t *>(data);
	std::lock_guard<std::mutex> lock(pipe.mutex);
	(pipe.*direction).emplace_back(bytes, bytes + size);
}

void closePipe(Pipe &pipe, bool Pipe::*closed)
{
	std::lock_guard<std::mutex> lock(pipe.mutex);
	pipe.*closed = true;
}

class MemoryListener : public Transport
{
public:
	MemoryListener(const std::string &name)
		: name(name)
		, acceptor(std::make_shared<Acceptor>())
	{
		Acceptors &acceptors = getAcceptors();
		std::lock_guard<std::mutex> lock(acceptors.mutex);
		std::weak_ptr<Acceptor> &entry = acceptors.map[name];
		if (!entry.expired())
			throw love::Exception("There already is a server at memory://%s", name.c_str());
		entry = acceptor;
	}

	~MemoryListener()
	{
		for (auto &pipe : pipes)
			closePipe(*pipe.second, &Pipe::serverClosed);
		{
			Acceptors &acceptors = getAcceptors();
			std::lock_guard<std::mutex> lock(acceptors.mutex);
			acceptors.map.erase(name);
		}
		std::lock_guard<std::mutex> lock(acceptor->mutex);
		for (auto &pipe : acceptor->waiting)
			closePipe(*pipe, &Pipe::serverClosed);
	}

	void update(Handler &handler) override
	{
		std::vector<std::shared_ptr<Pipe>> accepted;
		{
			std::lock_guard<std::mutex> lock(acceptor->mutex);
			accepted.swap(acceptor->waiting);
		}
		for (auto &pipe : accepted)
		{
			pipes[++lastId] = pipe;
			handler.connected(lastId, name);
		}

		for (auto it = pipes.begin(); it != pipes.end();)
		{
			bool open = readPipe(*it->second, &Pipe::toServer, &Pipe::clientClosed, it->first, handler);
			it = open ? std::next(it) : pipes.erase(it);
		}
	}

	void send(ConnectionId connection, const void *data, size_t size, Delivery, int) override
	{
		auto it = pipes.find(connection);
		if (it != pipes.end())
			writePipe(*it->second, &Pipe::toClient, data, size);
	}

	void close(ConnectionId connection) override
	{
		auto it = pipes.find(connection);
		if (it == pipes.end())
			return;
		closePipe(*it->second, &Pipe::serverClosed);
		pipes.erase(it);
	}

	std::string getAddress() const override { return name; }

private:
	std::string name;
	std::shared_ptr<Acceptor> acceptor;
	std::map<ConnectionId, std::shared_ptr<Pipe>> pipes;
	ConnectionId lastId = 0;
};

class MemoryConnector : public Transport
{
public:
	MemoryConnector(const std::string &name)
		: name(name)
	{
		Acceptors &acceptors = getAcceptors();
		std::lock_guard<std::mutex> lock(acceptors.mutex);
		auto it = acceptors.map.find(name);
		std::shared_ptr<Acceptor> acceptor = it != acceptors.map.end() ? it->second.lock() : nullptr;
		if (!acceptor)
			return;
		pipe = std::make_shared<Pipe>();
		std::lock_guard<std::mutex> acceptorLock(acceptor->mutex);
		acceptor->waiting.push_back(pipe);
	}

	~MemoryConnector()
	{
		if (pipe)
			closePipe(*pipe, &Pipe::clientClosed);
	}

	void update(Handler &handler) override
	{
		if (closed)
			return;
		if (!pipe)
		{
			closed = true;
			handler.disconnected(ID, "There is no server at memory://" + name);
			return;
		}
		if (!std::exchange(connected, true))
			handler.connected(ID, name);
		closed = !readPipe(*pipe, &Pipe::toClient, &Pipe::serverClosed, ID, handler);
	}

	void send(ConnectionId, const void *data, size_t size, Delivery, int) override
	{
		if (pipe && !closed)
			writePipe(*pipe, &Pipe::toServer, data, size);
	}

	void close(ConnectionId) override
	{
		if (pipe)
			closePipe(*pipe, &Pipe::clientClosed);
		closed = true;
	}

private:
	static constexpr ConnectionId ID = 1;

	std::string name;
	std::shared_ptr<Pipe> pipe;
	bool connected = false, closed = false;
};

}

TransportFactory getMemoryTransport()
{
	return {
		[](const std::string &address, const TransportSettings &) { return std::make_unique<MemoryListener>(address); },
		[](const std::string &address, const TransportSettings &) { return std::make_unique<MemoryConnector>(address); },
	};
}

}
}
