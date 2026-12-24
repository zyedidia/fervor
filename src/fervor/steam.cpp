#include "internal.h"

#include "fervor/steam.h"
#include "network/steam_sockets.h"
#include "steam_api.h"

namespace fervor
{
namespace steam
{

static bool started = false;
static bool overlayActive = false;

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
	if (!api.getUser() || !api.getFriends() || !api.getSockets() || !api.getNetworkUtils()
		|| !api.getMatchmaking() || !api.getUserStats() || !api.getUtils() || !api.getApps())
	{
		api.shutdown();
		return false;
	}
	started = true;
	overlayActive = false;
	api.initDispatch();
	api.initRelayNetworkAccess(api.getNetworkUtils());
	return true;
}

bool restartIfNecessary(uint32_t appId) { return getApi().restartIfNecessary(appId); }

const Api &getStartedApi()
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

uint32_t getAppId()
{
	const Api &api = getStartedApi();
	return api.getAppId(api.getUtils());
}

std::string getLanguage()
{
	const Api &api = getStartedApi();
	return api.getLanguage(api.getApps());
}

bool isDLCInstalled(uint32_t appId)
{
	const Api &api = getStartedApi();
	return api.isDLCInstalled(api.getApps(), appId);
}

static void checkName(bool known, const char *kind, const std::string &name)
{
	if (!known)
		throw love::Exception("Steam does not know the %s '%s', or it has another type.", kind, name.c_str());
}

std::vector<std::string> getAchievements()
{
	const Api &api = getStartedApi();
	std::vector<std::string> names;
	uint32_t count = api.getAchievementCount(api.getUserStats());
	for (uint32_t i = 0; i < count; i++)
		names.push_back(api.getAchievementName(api.getUserStats(), i));
	return names;
}

bool isAchieved(const std::string &name)
{
	const Api &api = getStartedApi();
	bool achieved = false;
	checkName(api.getAchievement(api.getUserStats(), name.c_str(), &achieved), "achievement", name);
	return achieved;
}

void achieve(const std::string &name)
{
	if (isAchieved(name))
		return;
	const Api &api = getStartedApi();
	checkName(api.setAchievement(api.getUserStats(), name.c_str()), "achievement", name);
	api.storeStats(api.getUserStats());
}

int32_t getIntStat(const std::string &name)
{
	const Api &api = getStartedApi();
	int32_t value = 0;
	checkName(api.getIntStat(api.getUserStats(), name.c_str(), &value), "stat", name);
	return value;
}

float getFloatStat(const std::string &name)
{
	const Api &api = getStartedApi();
	float value = 0;
	checkName(api.getFloatStat(api.getUserStats(), name.c_str(), &value), "stat", name);
	return value;
}

void setIntStat(const std::string &name, int32_t value)
{
	const Api &api = getStartedApi();
	checkName(api.setIntStat(api.getUserStats(), name.c_str(), value), "stat", name);
}

void setFloatStat(const std::string &name, float value)
{
	const Api &api = getStartedApi();
	checkName(api.setFloatStat(api.getUserStats(), name.c_str(), value), "stat", name);
}

void storeStats()
{
	const Api &api = getStartedApi();
	if (!api.storeStats(api.getUserStats()))
		throw love::Exception("Could not store the stats on Steam.");
}

void resetStats(bool achievements)
{
	const Api &api = getStartedApi();
	if (!api.resetStats(api.getUserStats(), achievements))
		throw love::Exception("Could not reset the stats on Steam.");
}

bool isOverlayEnabled()
{
	const Api &api = getStartedApi();
	return api.isOverlayEnabled(api.getUtils());
}

bool isOverlayActive()
{
	getStartedApi();
	return overlayActive;
}

void openOverlay(const std::string &page)
{
	const Api &api = getStartedApi();
	api.openOverlay(api.getFriends(), page.c_str());
}

void openOverlayURL(const std::string &url)
{
	const Api &api = getStartedApi();
	api.openOverlayURL(api.getFriends(), url.c_str(), 0);
}

void setPresence(const std::string &key, const std::string &value)
{
	const Api &api = getStartedApi();
	if (!api.setPresence(api.getFriends(), key.c_str(), value.c_str()))
		throw love::Exception("The key or value for Steam is too long, or there are too many.");
}

void clearPresence()
{
	const Api &api = getStartedApi();
	api.clearPresence(api.getFriends());
}

void update()
{
	if (!started)
		return;
	const Api &api = getApi();
	int32_t pipe = api.getPipe();
	api.runFrame(pipe);
	Callback callback;
	while (api.getNextCallback(pipe, &callback))
	{
		// The callback has to be freed even if handling it throws.
		std::vector<uint8_t> data(callback.data, callback.data + callback.size);
		if (callback.type != CALLBACK_CALL_COMPLETED)
		{
			api.freeLastCallback(pipe);
			if (callback.type == CALLBACK_OVERLAY_ACTIVATED)
				overlayActive = ((const OverlayActivated *) data.data())->active != 0;
			else
				sessions::handleCallback(callback.type, data.data());
			continue;
		}
		const auto &completed = *(const CallCompleted *) data.data();
		std::vector<uint8_t> result(completed.size);
		bool failed = false;
		bool available = api.getCallResult(pipe, completed.call, result.data(), (int) result.size(), completed.type, &failed);
		api.freeLastCallback(pipe);
		sessions::handleResult(completed.call, available && !failed ? result.data() : nullptr);
	}
	sessions::update();
}

void stop()
{
	if (!started)
		return;
	sessions::stop();
	started = false;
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
