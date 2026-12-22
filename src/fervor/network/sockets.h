#pragma once

#include "network.h"

#include <enet/enet.h>

namespace fervor
{
namespace network
{

// Sockets use the functions of ENet, which work on every desktop system.
void initializeSockets();
// Returns the address of a host, or of every interface for "*".
ENetAddress resolveAddress(const HostAddress &address);
std::string toString(const ENetAddress &address);

}
}
