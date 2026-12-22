#pragma once

#include "network.h"

#include <functional>
#include <memory>

namespace fervor
{
namespace network
{

// Identifies a connection of a transport, which must not use values again.
using ConnectionId = uint32_t;

struct TransportSettings
{
	// Larger packets are not sent, and can be rejected when they are received.
	size_t maxPacketSize = 0;
	int maxConnections = 1;
	// The time in seconds after which an attempt to connect fails.
	double timeout = 10;
};

// Moves packets between computers. Games do not use this directly. Implementing
// it adds support for another network service.
//
// A transport either listens for connections or makes a single one. The engine
// takes care of versions, logins, timeouts and reasons for disconnecting.
class FERVOR_API Transport
{
public:
	// Receives what happens during update.
	class FERVOR_API Handler
	{
	public:
		virtual ~Handler();
		// The address describes the other side.
		virtual void connected(ConnectionId connection, const std::string &address) = 0;
		// Called when a connection fails or is closed by the other side, but not
		// after calling close.
		virtual void disconnected(ConnectionId connection, const std::string &message) = 0;
		virtual void received(ConnectionId connection, const void *data, size_t size) = 0;
		// Reports that a part of a packet arrived. This keeps connections alive that
		// need a long time for a large packet.
		virtual void active(ConnectionId connection) = 0;
	};

	virtual ~Transport();

	// Sends and receives without waiting.
	virtual void update(Handler &handler) = 0;

	// Reliable packets have to arrive in order within a channel. Unreliable ones
	// can be lost, reordered, or treated as reliable.
	virtual void send(ConnectionId connection, const void *data, size_t size, Delivery delivery, int channel) = 0;
	// Closes a connection after sending the packets that are waiting. The
	// handler is not called for it anymore.
	virtual void close(ConnectionId connection) = 0;
	// Called instead of close if the other side does not need more packets because
	// it already ended the connection.
	virtual void release(ConnectionId connection) { close(connection); }
	// Sends as much as possible without waiting. Called before the transport is
	// destroyed.
	virtual void flush() {}

	// Returns the address that a listening transport is at.
	virtual std::string getAddress() const { return ""; }
};

// The address is the part after the scheme and "://". These throw or return null
// if the address cannot be used.
struct TransportFactory
{
	std::function<std::unique_ptr<Transport>(const std::string &address, const TransportSettings &settings)> listen;
	std::function<std::unique_ptr<Transport>(const std::string &address, const TransportSettings &settings)> connect;
};

// Makes a kind of address available to servers and clients. Either function can
// be empty.
FERVOR_API void registerTransport(const std::string &scheme, const TransportFactory &factory);

}
}
