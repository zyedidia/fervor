#include "../internal.h"

#include "network.h"

#ifndef LOVE_EMSCRIPTEN

#include "sockets.h"

#include "data/DataModule.h"
#include "timer/Timer.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <random>
#include <sstream>

#ifdef LOVE_MACOS
#include <sys/socket.h>
#endif

namespace fervor
{
namespace network
{

namespace
{

constexpr size_t MAX_HANDSHAKE_SIZE = 8192;
// How long closed connections can wait without sending anything.
constexpr double CLOSE_TIMEOUT = 10;
// Unreliable packets are dropped while more than this is waiting to be sent, so
// that they do not arrive late.
constexpr size_t MAX_UNRELIABLE_QUEUE = 64 * 1024;
constexpr size_t MAX_QUEUE = 16 * 1024 * 1024;
constexpr double MAX_QUEUE_TIME = 10;
// Limits the time that one update can take.
constexpr size_t MAX_READ = 1024 * 1024;

enum class Opcode : uint8_t
{
	Continuation = 0, Text = 1, Binary = 2, Close = 8, Ping = 9, Pong = 10,
};

std::string encodeBase64(const char *data, size_t size)
{
	size_t length = 0;
	char *encoded = love::data::encode(love::data::ENCODE_BASE64, data, size, length);
	std::string result(encoded, length);
	delete[] encoded;
	return result;
}

// Returns the value that proves that a server understood the handshake.
std::string getAcceptValue(const std::string &key)
{
	std::string input = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
	love::data::HashFunction::Value hash;
	love::data::hash(love::data::HashFunction::FUNCTION_SHA1, input.data(), input.size(), hash);
	return encodeBase64(hash.data, hash.size);
}

std::string toLower(std::string text)
{
	std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char) std::tolower(c); });
	return text;
}

struct HTTPHeader
{
	std::string firstLine;
	// The names are in lower case.
	std::map<std::string, std::string> fields;

	HTTPHeader(const std::string &text)
	{
		std::istringstream stream(text);
		std::getline(stream, firstLine);
		if (!firstLine.empty() && firstLine.back() == '\r')
			firstLine.pop_back();
		std::string line;
		while (std::getline(stream, line))
		{
			size_t colon = line.find(':');
			if (colon == std::string::npos)
				continue;
			size_t start = line.find_first_not_of(" \t", colon + 1), end = line.find_last_not_of(" \t\r");
			fields[toLower(line.substr(0, colon))] = start == std::string::npos || end < start ? "" : line.substr(start, end - start + 1);
		}
	}

	std::string get(const std::string &name) const
	{
		auto it = fields.find(name);
		return it != fields.end() ? it->second : "";
	}
};

// A TCP connection that follows RFC 6455 for either side.
class WebSocket
{
public:
	// Takes over a socket that was accepted by a server.
	WebSocket(ENetSocket socket, size_t maxPacketSize)
		: socket(socket)
		, isServer(true)
		, maxPacketSize(maxPacketSize)
		, state(State::Handshake)
	{
		configure();
	}

	// Connects to a server.
	WebSocket(const HostAddress &address, size_t maxPacketSize)
		: socket(ENET_SOCKET_NULL)
		, isServer(false)
		, maxPacketSize(maxPacketSize)
		, state(State::Connecting)
		, random(std::random_device{}())
	{
		ENetAddress a = resolveAddress(address);
		socket = enet_socket_create(ENET_SOCKET_TYPE_STREAM);
		if (socket == ENET_SOCKET_NULL)
			throw love::Exception("Could not create a socket.");
		configure();
		if (enet_socket_connect(socket, &a) < 0)
		{
			enet_socket_destroy(socket);
			throw love::Exception("Could not connect to %s.", address.host.c_str());
		}

		char bytes[16];
		for (char &byte : bytes)
			byte = (char) random();
		key = encodeBase64(bytes, sizeof(bytes));
		out = "GET " + (address.path.empty() ? "/" : address.path) + " HTTP/1.1\r\n"
			"Host: " + address.host + ":" + std::to_string(address.port) + "\r\n"
			"Upgrade: websocket\r\nConnection: Upgrade\r\n"
			"Sec-WebSocket-Key: " + key + "\r\nSec-WebSocket-Version: 13\r\n\r\n";
	}

	WebSocket(const WebSocket &) = delete;
	WebSocket &operator=(const WebSocket &) = delete;

	~WebSocket()
	{
		enet_socket_destroy(socket);
	}

	bool isOpen() const { return state == State::Open; }
	bool isClosed() const { return state == State::Closed; }
	double getAge() const { return love::timer::Timer::getTime() - started; }
	const std::string &getError() const { return error; }

	// Sends and receives without waiting. Calls the function with every packet.
	template <typename Function>
	void update(Function received)
	{
		if (state == State::Connecting && !finishConnecting())
			return;
		if (state == State::Closed)
			return;

		// This reads first, because the other side can have sent more packets before
		// it closed the connection.
		bool open = read();
		if (state == State::Handshake)
			readHandshake();
		while (state == State::Open && readFrame(received)) {}
		if (!open && state != State::Closed)
			fail("The connection was closed.");
		write();
		if (state == State::Closing)
			finishClosing();
	}

	// Returns whether anything arrived since the last call.
	bool wasActive() { return std::exchange(active, false); }

	void send(const void *data, size_t size, Delivery delivery)
	{
		if (state != State::Open)
			return;
		if (delivery == Delivery::Unreliable && out.size() > MAX_UNRELIABLE_QUEUE)
			return;
		// Large amounts of data are fine as long as they arrive in time.
		double time = love::timer::Timer::getTime();
		if (out.size() <= MAX_QUEUE)
			lastSmall = time;
		else if (time - lastSmall > MAX_QUEUE_TIME)
			return fail("The other side receives too slowly.");
		writeFrame(Opcode::Binary, static_cast<const char *>(data), size);
	}

	void close()
	{
		if (state != State::Open)
		{
			state = State::Closed;
			return;
		}
		const char normal[] = {'\x03', '\xE8'};
		writeFrame(Opcode::Close, normal, sizeof(normal));
		state = State::Closing;
		closed = love::timer::Timer::getTime();
		write();
	}

	void write()
	{
		if (state == State::Connecting || state == State::Closed || isBroken)
			return;
		size_t sent = 0;
		while (sent < out.size())
		{
			ENetBuffer buffer;
			buffer.data = &out[sent];
			buffer.dataLength = std::min<size_t>(out.size() - sent, 64 * 1024);
			int result = enet_socket_send(socket, nullptr, &buffer, 1);
			if (result < 0)
			{
				// The next time that this reads, it notices that the connection ended.
				out.clear();
				isBroken = true;
				return;
			}
			if (result == 0)
				break;
			sent += (size_t) result;
		}
		out.erase(0, sent);
	}

private:
	enum class State
	{
		Connecting, Handshake, Open, Closing, Closed,
	};

	void configure()
	{
		enet_socket_set_option(socket, ENET_SOCKOPT_NONBLOCK, 1);
		enet_socket_set_option(socket, ENET_SOCKOPT_NODELAY, 1);
#ifdef LOVE_MACOS
		// Sending to a closed connection would end the program otherwise.
		int enable = 1;
		setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &enable, sizeof(enable));
#endif
	}

	void fail(const std::string &message)
	{
		if (error.empty())
			error = message;
		state = State::Closed;
	}

	// Waits until the other side has closed the connection as well. The system would
	// discard packets that it did not read yet otherwise.
	void finishClosing()
	{
		double time = love::timer::Timer::getTime();
		if (out.size() < lastSize)
			closed = time;
		lastSize = out.size();
		if (out.empty() && !std::exchange(isShutDown, true))
		{
			enet_socket_shutdown(socket, ENET_SOCKET_SHUTDOWN_WRITE);
			closed = time;
		}
		if (time - closed > CLOSE_TIMEOUT)
			state = State::Closed;
	}

	bool finishConnecting()
	{
		enet_uint32 condition = ENET_SOCKET_WAIT_SEND;
		int socketError = 0;
		if (enet_socket_wait(socket, &condition, 0) < 0 || enet_socket_get_option(socket, ENET_SOCKOPT_ERROR, &socketError) < 0 || socketError != 0)
			fail("Could not connect to the server.");
		else if (condition & ENET_SOCKET_WAIT_SEND)
			state = State::Handshake;
		return state == State::Handshake;
	}

	// Returns false if the other side closed the connection.
	bool read()
	{
		char data[16 * 1024];
		for (size_t total = 0; total < MAX_READ;)
		{
			// Receiving fails if there is no data, so this checks for it first.
			enet_uint32 condition = ENET_SOCKET_WAIT_RECEIVE;
			if (enet_socket_wait(socket, &condition, 0) < 0)
				return false;
			if (!(condition & ENET_SOCKET_WAIT_RECEIVE))
				return !isBroken;
			ENetBuffer buffer;
			buffer.data = data;
			buffer.dataLength = sizeof(data);
			int size = enet_socket_receive(socket, nullptr, &buffer, 1);
			if (size <= 0)
				return false;
			// Data that arrives after closing is not needed.
			if (state != State::Closing)
				in.append(data, (size_t) size);
			active = true;
			total += (size_t) size;
		}
		return true;
	}

	void readHandshake()
	{
		size_t end = in.find("\r\n\r\n");
		if (end == std::string::npos ? in.size() > MAX_HANDSHAKE_SIZE : end > MAX_HANDSHAKE_SIZE)
			return fail("The handshake is too long.");
		if (end == std::string::npos)
			return;
		HTTPHeader header(in.substr(0, end + 2));
		in.erase(0, end + 4);

		bool upgrades = toLower(header.get("upgrade")).find("websocket") != std::string::npos;
		if (isServer)
		{
			std::string clientKey = header.get("sec-websocket-key");
			if (header.firstLine.compare(0, 4, "GET ") != 0 || !upgrades || clientKey.empty() || header.get("sec-websocket-version") != "13")
			{
				out = "HTTP/1.1 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
				write();
				return fail("The client did not request a WebSocket.");
			}
			out = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
				"Sec-WebSocket-Accept: " + getAcceptValue(clientKey) + "\r\n\r\n";
		}
		else if (header.firstLine.compare(0, 12, "HTTP/1.1 101") != 0 || !upgrades || header.get("sec-websocket-accept") != getAcceptValue(key))
			return fail("The server did not accept a WebSocket.");
		state = State::Open;
	}

	// Reads a frame from the received data. Returns false if it is incomplete.
	template <typename Function>
	bool readFrame(Function &received)
	{
		auto byte = [&](size_t i) { return static_cast<uint8_t>(in[position + i]); };
		size_t available = in.size() - position, headerSize = 2;
		if (available < headerSize)
			return finishReading();

		bool final = byte(0) & 0x80, masked = byte(1) & 0x80;
		auto opcode = static_cast<Opcode>(byte(0) & 0xF);
		uint64_t size = byte(1) & 0x7F;
		bool isControl = byte(0) & 0x8;
		// Clients have to mask frames, and servers must not. The other bits belong
		// to extensions, which were not negotiated.
		if ((byte(0) & 0x70) || masked != isServer || (isControl && (!final || size > 125)))
			return failProtocol();

		int sizeBytes = size == 126 ? 2 : size == 127 ? 8 : 0;
		headerSize += (size_t) sizeBytes + (masked ? 4 : 0);
		if (available < headerSize)
			return finishReading();
		if (sizeBytes > 0)
		{
			size = 0;
			for (int i = 0; i < sizeBytes; i++)
				size = size << 8 | byte(2 + (size_t) i);
		}
		if (size > maxPacketSize || message.size() + size > maxPacketSize)
			return failProtocol();
		if (available - headerSize < size)
			return finishReading();

		std::string payload = in.substr(position + headerSize, (size_t) size);
		if (masked)
		{
			for (size_t i = 0; i < payload.size(); i++)
				payload[i] = (char) (payload[i] ^ in[position + headerSize - 4 + i % 4]);
		}
		position += headerSize + (size_t) size;

		switch (opcode)
		{
		case Opcode::Binary:
		case Opcode::Continuation:
			if (fragmented != (opcode == Opcode::Continuation))
				return failProtocol();
			message += payload;
			fragmented = !final;
			if (final)
			{
				received(message.data(), message.size());
				message.clear();
			}
			return true;
		case Opcode::Close:
			writeFrame(Opcode::Close, payload.data(), std::min<size_t>(payload.size(), 2));
			write();
			fail("The connection was closed.");
			return false;
		case Opcode::Ping:
			// Many pings without reading the answers must not use a lot of memory.
			if (out.size() <= MAX_UNRELIABLE_QUEUE)
				writeFrame(Opcode::Pong, payload.data(), payload.size());
			return true;
		case Opcode::Pong:
			return true;
		default:
			return failProtocol();
		}
	}

	// Removes the frames that were read.
	bool finishReading()
	{
		in.erase(0, position);
		position = 0;
		return false;
	}

	bool failProtocol()
	{
		fail("Invalid data was received.");
		return false;
	}

	void writeFrame(Opcode opcode, const char *data, size_t size)
	{
		out += (char) (0x80 | (int) opcode);
		int mask = isServer ? 0 : 0x80;
		if (size < 126)
			out += (char) (mask | (int) size);
		else
		{
			int sizeBytes = size <= 0xFFFF ? 2 : 8;
			out += (char) (mask | (sizeBytes == 2 ? 126 : 127));
			for (int i = sizeBytes - 1; i >= 0; i--)
				out += (char) ((uint64_t) size >> (i * 8));
		}
		size_t start = out.size();
		if (isServer)
		{
			out.append(data, size);
			return;
		}
		char bytes[4];
		for (char &byte : bytes)
			byte = (char) random();
		out.append(bytes, sizeof(bytes));
		start += sizeof(bytes);
		out.append(data, size);
		for (size_t i = 0; i < size; i++)
			out[start + i] = (char) (out[start + i] ^ bytes[i % 4]);
	}

	ENetSocket socket;
	bool isServer;
	size_t maxPacketSize;
	State state;
	std::mt19937 random;
	std::string key;
	std::string error;
	double started = love::timer::Timer::getTime();
	// The last time that something was sent after closing.
	double closed = 0;
	size_t lastSize = 0;
	bool isShutDown = false;
	bool isBroken = false;
	bool active = false;
	// The last time that the data that waits to be sent was below the limit.
	double lastSmall = started;

	std::string in, out;
	// The start of the next frame in the received data.
	size_t position = 0;
	// The parts of a packet that was split into several frames.
	std::string message;
	bool fragmented = false;
};

class WebSocketListener : public Transport
{
public:
	WebSocketListener(const HostAddress &address, const TransportSettings &settings)
		: settings(settings)
		, host(address.host)
	{
		initializeSockets();
		ENetAddress a = resolveAddress(address);
		socket = enet_socket_create(ENET_SOCKET_TYPE_STREAM);
		if (socket == ENET_SOCKET_NULL)
			throw love::Exception("Could not create a socket.");
		enet_socket_set_option(socket, ENET_SOCKOPT_NONBLOCK, 1);
#ifndef LOVE_WINDOWS
		// Allows restarting a server at once. Windows does not need this, and would
		// let other programs use the same port.
		enet_socket_set_option(socket, ENET_SOCKOPT_REUSEADDR, 1);
#endif
		if (enet_socket_bind(socket, &a) < 0 || enet_socket_listen(socket, 64) < 0 || enet_socket_get_address(socket, &a) < 0)
		{
			enet_socket_destroy(socket);
			throw love::Exception("Could not listen at TCP port %d.", address.port);
		}
		port = a.port;
	}

	~WebSocketListener()
	{
		enet_socket_destroy(socket);
	}

	void update(Handler &handler) override
	{
		accept();
		for (auto it = clients.begin(); it != clients.end();)
		{
			ConnectionId id = it->first;
			Client &client = it->second;
			client.socket->update([&](const void *data, size_t size)
			{
				connect(id, client, handler);
				handler.received(id, data, size);
			});
			if (client.socket->isOpen())
				connect(id, client, handler);
			if (client.socket->wasActive() && client.connected)
				handler.active(id);

			bool expired = !client.connected && client.socket->getAge() > settings.timeout;
			if (!client.socket->isClosed() && !expired)
			{
				++it;
				continue;
			}
			if (client.connected)
				handler.disconnected(id, client.socket->getError());
			it = clients.erase(it);
		}

		auto isClosed = [](const std::unique_ptr<WebSocket> &s) { return s->isClosed(); };
		for (auto &closed : closing)
			closed->update([](const void *, size_t) {});
		closing.erase(std::remove_if(closing.begin(), closing.end(), isClosed), closing.end());
	}

	void send(ConnectionId connection, const void *data, size_t size, Delivery delivery, int) override
	{
		auto it = clients.find(connection);
		if (it != clients.end())
			it->second.socket->send(data, size, delivery);
	}

	void close(ConnectionId connection) override
	{
		auto it = clients.find(connection);
		if (it == clients.end())
			return;
		it->second.socket->close();
		closing.push_back(std::move(it->second.socket));
		clients.erase(it);
	}

	void flush() override
	{
		for (auto &client : clients)
			client.second.socket->write();
	}

	std::string getAddress() const override { return host + ":" + std::to_string(port); }

private:
	struct Client
	{
		std::unique_ptr<WebSocket> socket;
		std::string address;
		bool connected = false;
	};

	void accept()
	{
		// Connections that are closing do not keep others from connecting, up to a
		// limit.
		while ((int) clients.size() < settings.maxConnections && (int) closing.size() < settings.maxConnections)
		{
			ENetAddress address;
			ENetSocket accepted = enet_socket_accept(socket, &address);
			if (accepted == ENET_SOCKET_NULL)
				break;
			clients[++lastId] = {std::make_unique<WebSocket>(accepted, settings.maxPacketSize), toString(address)};
		}
	}

	static void connect(ConnectionId id, Client &client, Handler &handler)
	{
		if (!std::exchange(client.connected, true))
			handler.connected(id, client.address);
	}

	TransportSettings settings;
	std::string host;
	uint16_t port;
	ENetSocket socket;
	std::map<ConnectionId, Client> clients;
	std::vector<std::unique_ptr<WebSocket>> closing;
	ConnectionId lastId = 0;
};

class WebSocketConnector : public Transport
{
public:
	WebSocketConnector(const HostAddress &address, const TransportSettings &settings)
		: host(address.host + ":" + std::to_string(address.port))
	{
		initializeSockets();
		socket = std::make_unique<WebSocket>(address, settings.maxPacketSize);
	}

	void update(Handler &handler) override
	{
		if (!socket)
			return;
		socket->update([&](const void *data, size_t size)
		{
			connect(handler);
			if (!closed)
				handler.received(ID, data, size);
		});
		if (socket->isOpen())
			connect(handler);
		if (socket->wasActive() && connected && !closed)
			handler.active(ID);
		if (!socket->isClosed())
			return;
		if (!closed)
			handler.disconnected(ID, socket->getError());
		socket.reset();
	}

	void send(ConnectionId, const void *data, size_t size, Delivery delivery, int) override
	{
		if (socket)
			socket->send(data, size, delivery);
	}

	void close(ConnectionId) override
	{
		closed = true;
		if (socket)
			socket->close();
	}

	void flush() override
	{
		if (socket)
			socket->write();
	}

private:
	static constexpr ConnectionId ID = 1;

	void connect(Handler &handler)
	{
		if (!closed && !std::exchange(connected, true))
			handler.connected(ID, host);
	}

	std::string host;
	std::unique_ptr<WebSocket> socket;
	bool connected = false, closed = false;
};

}

TransportFactory getWebSocketTransport()
{
	return {
		[](const std::string &address, const TransportSettings &settings) { return std::make_unique<WebSocketListener>(parseAddress(address), settings); },
		[](const std::string &address, const TransportSettings &settings) { return std::make_unique<WebSocketConnector>(parseAddress(address, 80), settings); },
	};
}

TransportFactory getSecureWebSocketTransport() { return {}; }

}
}

#endif
