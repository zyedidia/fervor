#include "../internal.h"

#ifndef LOVE_EMSCRIPTEN

#include "sockets.h"

namespace fervor
{
namespace network
{

void initializeSockets()
{
	static const int result = enet_initialize();
	if (result != 0)
		throw love::Exception("Could not initialize sockets.");
}

ENetAddress resolveAddress(const HostAddress &address)
{
	ENetAddress result;
	result.host = ENET_HOST_ANY;
	result.port = address.port;
	if (address.host != "*" && enet_address_set_host(&result, address.host.c_str()) != 0)
		throw love::Exception("Could not find the host '%s'.", address.host.c_str());
	return result;
}

std::string toString(const ENetAddress &address)
{
	char host[64] = "";
	enet_address_get_host_ip(&address, host, sizeof(host));
	return std::string(host) + ":" + std::to_string(address.port);
}

}
}

#endif
