#include "internal.h"

#include "fervor/steam.h"
#include "network/network.h"

#ifdef FERVOR_STEAM

#include "network/steam_sockets.h"

#include <steam/steam_api.h>

namespace fervor
{
namespace steam
{

static bool started = false;

bool isSupported() { return true; }
bool isStarted() { return started; }

bool start()
{
	if (started)
		return true;
	SteamErrMsg error;
	if (SteamAPI_InitEx(&error) != k_ESteamAPIInitResult_OK)
		return false;
	started = true;
	SteamNetworkingUtils()->InitRelayNetworkAccess();
	return true;
}

static void checkStarted()
{
	if (!started)
		throw love::Exception("Steam has to be started first.");
}

uint64_t getUserId()
{
	checkStarted();
	return SteamUser()->GetSteamID().ConvertToUint64();
}

std::string getUserName()
{
	checkStarted();
	return SteamFriends()->GetPersonaName();
}

void update()
{
	if (started)
		SteamAPI_RunCallbacks();
}

void stop()
{
	if (std::exchange(started, false))
		SteamAPI_Shutdown();
}

}

namespace network
{

// The port only separates several servers of one player.
static std::unique_ptr<Transport> listenOnSteam(const std::string &address, const TransportSettings &settings)
{
	steam::checkStarted();
	int port = parseAddress(address.empty() || address[0] == ':' ? "*" + address : address, 0).port;
	auto transport = std::make_unique<SteamSockets>(SteamNetworkingSockets(), SteamNetworkingUtils(), settings);
	transport->listen(std::to_string(steam::getUserId()) + ":" + std::to_string(port), [=](const SteamSockets::Options &options)
	{
		return SteamNetworkingSockets()->CreateListenSocketP2P(port, (int) options.size(), options.data());
	});
	return transport;
}

static std::unique_ptr<Transport> connectOnSteam(const std::string &address, const TransportSettings &settings)
{
	steam::checkStarted();
	HostAddress parsed = parseAddress(address, 0);
	if (parsed.host.size() > 19 || parsed.host.find_first_not_of("0123456789") != std::string::npos)
		throw love::Exception("'%s' is not a Steam ID.", parsed.host.c_str());
	SteamNetworkingIdentity identity;
	identity.Clear();
	identity.SetSteamID64(std::stoull(parsed.host));
	auto transport = std::make_unique<SteamSockets>(SteamNetworkingSockets(), SteamNetworkingUtils(), settings);
	transport->connect([&](const SteamSockets::Options &options)
	{
		return SteamNetworkingSockets()->ConnectP2P(identity, parsed.port, (int) options.size(), options.data());
	});
	return transport;
}

TransportFactory getSteamTransport() { return {listenOnSteam, connectOnSteam}; }

}
}

#else

namespace fervor
{
namespace steam
{

[[noreturn]] static void throwUnsupported()
{
	throw love::Exception("The engine was built without the Steamworks SDK.");
}

bool isSupported() { return false; }
bool start() { throwUnsupported(); }
bool isStarted() { return false; }
uint64_t getUserId() { throwUnsupported(); }
std::string getUserName() { throwUnsupported(); }
void update() {}
void stop() {}

}

namespace network
{

TransportFactory getSteamTransport() { return {}; }

}
}

#endif
