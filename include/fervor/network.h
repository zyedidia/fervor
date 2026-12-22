#pragma once

#include "core.h"

#include <cstring>
#include <optional>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

namespace fervor
{
namespace network
{

// The contents of a message. Writer and Reader convert values to and from it.
using Message = std::vector<uint8_t>;

// Identifies a client of a server. Values are not used again.
using PeerId = uint32_t;

// The peer in the events of clients.
constexpr PeerId SERVER = 0;

// Reliable messages always arrive in order. Unreliable ones can be lost, but do
// not arrive late or twice. The order only applies to messages of the same
// delivery and channel.
enum class Delivery
{
	Reliable, Unreliable,
};
FERVOR_ENUM(Delivery);

// Messages in one channel do not wait for lost messages in another, unless a lot
// of data is on its way.
constexpr int CHANNEL_COUNT = 8;

enum class DisconnectReason
{
	// The other side called disconnect, or was closed.
	Closed,
	// The connection could not be made.
	Unreachable,
	// Nothing was received for too long, or the connection broke.
	Lost,
	ServerFull,
	// The other side uses a different version of the game.
	VersionMismatch,
	// The other side sent something invalid.
	InvalidData,
};
FERVOR_ENUM(DisconnectReason);

struct Connected
{
	PeerId peer = SERVER;
	// The data in the settings of the client. It can have any contents, so a
	// server has to check it. This is empty for clients.
	Message login;
};

// Not sent after calling disconnect. If the program of the other side ends without
// disconnecting, this can take as long as the timeout.
struct Disconnected
{
	PeerId peer = SERVER;
	DisconnectReason reason = DisconnectReason::Closed;
	// The text that was given to disconnect, or details about an error.
	std::string message;
};

struct Received
{
	PeerId peer = SERVER;
	int channel = 0;
	Message message;
};

using Event = std::variant<Connected, Disconnected, Received>;

struct Stats
{
	// The time in seconds for a message to arrive and be answered.
	double ping = 0;
	uint64_t bytesSent = 0;
	uint64_t bytesReceived = 0;
};

// Simulates a bad connection for messages that are sent.
struct Conditions
{
	// Added in seconds to every message.
	double latency = 0;
	// The maximum of a random addition to the latency.
	double jitter = 0;
	// The fraction of messages that are lost. Reliable ones are delayed instead.
	double loss = 0;
};

struct Settings
{
	// Clients can only connect to servers with the same version.
	std::string version;
	// The time in seconds without receiving anything after which a connection
	// is lost. The other side sends something every second, so this should be at
	// least a few seconds.
	double timeout = 10;
	// Servers and clients should have the same maximum. Steam only supports messages
	// of up to 500 KB.
	size_t maxMessageSize = 64 * 1024;
	Conditions conditions;
};

struct ServerSettings : Settings
{
	int maxPeers = 32;
};

struct ClientSettings : Settings
{
	// Sent to the server with the request to connect.
	Message login;
};

// Accepts connections from clients. Servers do not need a window or graphics.
// Like clients, they can be used in any thread, but only in one at a time.
class FERVOR_API Server : public Object
{
public:
	// Accepts connections at an address. This can be called several times with
	// different kinds of addresses. A port of 0 chooses a free one.
	void listen(const std::string &address);
	// Returns the addresses with the actual ports.
	std::vector<std::string> getListenAddresses() const;

	// Returns the next event, or nothing when all current events were returned.
	// This also sends and receives, so it has to be called regularly.
	std::optional<Event> poll();

	// Returns false if the peer is not connected anymore, which can be the case
	// before its Disconnected event was returned.
	bool send(PeerId peer, const Message &message, Delivery delivery = Delivery::Reliable, int channel = 0);
	// Sends to every peer, except for one if it is given.
	void broadcast(const Message &message, Delivery delivery = Delivery::Reliable, int channel = 0, std::optional<PeerId> except = {});
	// The peer still gets the messages that were sent before, as long as the server
	// is polled.
	void disconnect(PeerId peer, const std::string &message = "");
	// Disconnects all peers and stops listening. Only messages that can be sent at
	// once still arrive, so a server can disconnect its peers first and close later.
	void close(const std::string &message = "");

	std::vector<PeerId> getPeers() const;
	bool isConnected(PeerId peer) const;
	// Returns where a peer connected from. The format depends on the kind of
	// connection. This and getStats throw if the peer is not connected.
	std::string getAddress(PeerId peer) const;
	Stats getStats(PeerId peer) const;
	void setConditions(const Conditions &conditions);
};

enum class ClientState
{
	Connecting, Connected, Disconnected,
};
FERVOR_ENUM(ClientState);

// A connection to a server.
class FERVOR_API Client : public Object
{
public:
	ClientState getState() const;

	// Returns the next event, or nothing when all current events were returned.
	// This also sends and receives, so it has to be called regularly.
	std::optional<Event> poll();

	// Returns false if the client is not connected.
	bool send(const Message &message, Delivery delivery = Delivery::Reliable, int channel = 0);
	// The server still gets the messages that were sent before, as long as the
	// client is polled.
	void disconnect(const std::string &message = "");

	Stats getStats() const;
	void setConditions(const Conditions &conditions);
};

FERVOR_API Server newServer(const ServerSettings &settings = {});

// Starts to connect to a server. The result is the first event of the client.
//
//   memory://name       a server in the same program
//   udp://host:port     a server on another computer, not available on the web
//   ws://host:port/path a WebSocket
//   wss://host/path     an encrypted WebSocket, only available on the web
//   steam://id:port     a player on Steam, if the engine was built with it
//
// Servers listen at the same kinds of addresses, but only at memory:// on the
// web. They use * as the host to accept connections from everywhere, and
// steam://:port. Looking up the name of a host can block.
FERVOR_API Client connect(const std::string &address, const ClientSettings &settings = {});

// Returns whether clients can use a kind of address, like "udp".
FERVOR_API bool canConnect(const std::string &scheme);
FERVOR_API bool canListen(const std::string &scheme);

// Appends values to a message.
class Writer
{
public:
	template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>>>
	void write(T value)
	{
		if constexpr (std::is_same_v<T, bool>)
			write<uint8_t>(value ? 1 : 0);
		else if constexpr (std::is_enum_v<T>)
			write(static_cast<std::underlying_type_t<T>>(value));
		else if constexpr (std::is_floating_point_v<T>)
		{
			std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t> bits;
			static_assert(sizeof(bits) == sizeof(value));
			std::memcpy(&bits, &value, sizeof(bits));
			write(bits);
		}
		else
		{
			// The lowest byte comes first on every platform.
			auto bits = static_cast<std::make_unsigned_t<T>>(value);
			for (size_t i = 0; i < sizeof(T); i++)
				message.push_back(static_cast<uint8_t>(bits >> (i * 8)));
		}
	}

	void write(Vec2 v) { write(v.x); write(v.y); }
	void write(Vec3 v) { write(v.x); write(v.y); write(v.z); }

	// Writes a size with few bytes if it is small.
	void writeSize(size_t size)
	{
		for (; size >= 0x80; size >>= 7)
			message.push_back(static_cast<uint8_t>(size | 0x80));
		message.push_back(static_cast<uint8_t>(size));
	}

	void write(const std::string &string)
	{
		writeSize(string.size());
		message.insert(message.end(), string.begin(), string.end());
	}
	void write(const char *string) { write(std::string(string)); }

	void write(const Message &bytes)
	{
		writeSize(bytes.size());
		message.insert(message.end(), bytes.begin(), bytes.end());
	}

	const Message &getMessage() const { return message; }
	operator const Message &() const { return message; }

private:
	Message message;
};

// Reads values in the order they were written. The message has to exist for as
// long as the reader.
//
// Messages can have any contents, so reading past the end does not throw. It
// returns zeros or empty values, and isValid returns false from then on.
class Reader
{
public:
	Reader(const Message &message) : position(message.data()), end(message.data() + message.size()) {}
	Reader(Message &&) = delete;

	template <typename T>
	T read()
	{
		if constexpr (std::is_same_v<T, std::string>)
		{
			size_t size = readLength();
			std::string value(reinterpret_cast<const char *>(position), size);
			position += size;
			return value;
		}
		else if constexpr (std::is_same_v<T, Message>)
		{
			size_t size = readLength();
			Message value(position, position + size);
			position += size;
			return value;
		}
		else if constexpr (std::is_same_v<T, Vec2>)
		{
			float x = read<float>();
			return {x, read<float>()};
		}
		else if constexpr (std::is_same_v<T, Vec3>)
		{
			float x = read<float>(), y = read<float>();
			return {x, y, read<float>()};
		}
		else if constexpr (std::is_same_v<T, bool>)
			return read<uint8_t>() != 0;
		else if constexpr (std::is_enum_v<T>)
			return static_cast<T>(read<std::underlying_type_t<T>>());
		else if constexpr (std::is_floating_point_v<T>)
		{
			auto bits = read<std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>>();
			T value;
			static_assert(sizeof(bits) == sizeof(value));
			std::memcpy(&value, &bits, sizeof(value));
			return value;
		}
		else
		{
			static_assert(std::is_integral_v<T>);
			if (!valid || getRemaining() < sizeof(T))
			{
				valid = false;
				return 0;
			}
			std::make_unsigned_t<T> bits = 0;
			for (size_t i = 0; i < sizeof(T); i++)
				bits = static_cast<std::make_unsigned_t<T>>(bits | (static_cast<std::make_unsigned_t<T>>(*position++) << (i * 8)));
			return static_cast<T>(bits);
		}
	}

	size_t readSize()
	{
		uint64_t size = 0;
		for (int shift = 0; shift < 35; shift += 7)
		{
			uint8_t byte = read<uint8_t>();
			size |= static_cast<uint64_t>(byte & 0x7F) << shift;
			if (!(byte & 0x80))
				return static_cast<size_t>(size);
		}
		valid = false;
		return 0;
	}

	bool isValid() const { return valid; }
	size_t getRemaining() const { return static_cast<size_t>(end - position); }
	// Returns whether everything was read without errors.
	bool isComplete() const { return valid && position == end; }

private:
	size_t readLength()
	{
		size_t size = readSize();
		if (valid && size <= getRemaining())
			return size;
		valid = false;
		return 0;
	}

	const uint8_t *position;
	const uint8_t *end;
	bool valid = true;
};

}
}
