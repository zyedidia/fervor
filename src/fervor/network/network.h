#pragma once

#include "fervor/transport.h"

namespace fervor
{
namespace network
{

struct HostAddress
{
	std::string host;
	uint16_t port = 0;
	// Begins with a slash if it is not empty.
	std::string path;
};

// Splits an address like "host:port/path".
HostAddress parseAddress(const std::string &address, std::optional<uint16_t> defaultPort = {});

TransportFactory getMemoryTransport();
TransportFactory getUDPTransport();
TransportFactory getWebSocketTransport();
TransportFactory getSecureWebSocketTransport();
TransportFactory getSteamTransport();

}
}
