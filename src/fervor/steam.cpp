#include "internal.h"

#include "fervor/steam.h"
#include "network/steam_sockets.h"
#include "steam_api.h"

namespace fervor
{
namespace steam
{

static bool started = false;

bool isSupported()
{
	try
	{
		getApi();
		return true;
	}
	catch (const std::exception &)
	{
		return false;
	}
}

bool isStarted() { return started; }

bool start()
{
	if (started)
		return true;
	const Api &api = getApi();
	char error[MAX_ERROR_LENGTH];
	if (api.init(error) != 0)
		return false;
	// Steam clients that are too old do not have all interfaces.
	if (!api.getUser() || !api.getFriends() || !api.getSockets() || !api.getNetworkUtils())
	{
		api.shutdown();
		return false;
	}
	started = true;
	api.initRelayNetworkAccess(api.getNetworkUtils());
	return true;
}

static const Api &getStartedApi()
{
	const Api &api = getApi();
	if (!started)
		throw love::Exception("Steam has to be started first.");
	return api;
}

uint64_t getUserId()
{
	const Api &api = getStartedApi();
	return api.getSteamId(api.getUser());
}

std::string getUserName()
{
	const Api &api = getStartedApi();
	return api.getPersonaName(api.getFriends());
}

void update()
{
	if (started)
		getApi().runCallbacks();
}

void stop()
{
	if (std::exchange(started, false))
		getApi().shutdown();
}

}

namespace network
{

// The port only separates several servers of one player.
static std::unique_ptr<Transport> listenOnSteam(const std::string &address, const TransportSettings &settings)
{
	const steam::Api &api = steam::getStartedApi();
	int port = parseAddress(address.empty() || address[0] == ':' ? "*" + address : address, 0).port;
	auto transport = std::make_unique<SteamSockets>(api, settings);
	transport->listen(std::to_string(steam::getUserId()) + ":" + std::to_string(port), port);
	return transport;
}

static std::unique_ptr<Transport> connectOnSteam(const std::string &address, const TransportSettings &settings)
{
	const steam::Api &api = steam::getStartedApi();
	HostAddress parsed = parseAddress(address, 0);
	if (parsed.host.size() > 19 || parsed.host.find_first_not_of("0123456789") != std::string::npos)
		throw love::Exception("'%s' is not a Steam ID.", parsed.host.c_str());
	auto transport = std::make_unique<SteamSockets>(api, settings);
	transport->connect(std::stoull(parsed.host), parsed.port);
	return transport;
}

TransportFactory getSteamTransport()
{
	if (!steam::isSupported())
		return {};
	return {listenOnSteam, connectOnSteam};
}

}
}
