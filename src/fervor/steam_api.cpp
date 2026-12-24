#include "internal.h"

#include "steam_api.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_loadso.h>

namespace fervor
{
namespace steam
{

// The library is next to the engine or next to the program.
static SDL_SharedObject *openLibrary()
{
	std::vector<std::string> paths;
	const char *basePath = SDL_GetBasePath();
	std::string directory = basePath ? basePath : "";
#if defined(LOVE_WINDOWS)
	paths = {directory + "steam_api64.dll"};
#elif defined(LOVE_MACOS)
	paths = {"@loader_path/libsteam_api.dylib", "@executable_path/libsteam_api.dylib"};
#elif defined(LOVE_LINUX)
	paths = {"$ORIGIN/libsteam_api.so", directory + "libsteam_api.so"};
#endif
	for (const std::string &path : paths)
	{
		if (SDL_SharedObject *library = SDL_LoadObject(path.c_str()))
			return library;
	}
	if (paths.empty())
		throw love::Exception("Steam is not available on this system.");
	throw love::Exception("Could not load the Steamworks library: %s", SDL_GetError());
}

template <typename Function>
static void load(SDL_SharedObject *library, Function &function, const char *name)
{
	function = reinterpret_cast<Function>(SDL_LoadFunction(library, name));
	if (!function)
		throw love::Exception("The version of the Steamworks library is not supported, because it does not have %s.", name);
}

static void loadAll(SDL_SharedObject *library, Api &api)
{
	load(library, api.init, "SteamAPI_InitFlat");
	load(library, api.shutdown, "SteamAPI_Shutdown");
	load(library, api.restartIfNecessary, "SteamAPI_RestartAppIfNecessary");

	load(library, api.getPipe, "SteamAPI_GetHSteamPipe");
	load(library, api.initDispatch, "SteamAPI_ManualDispatch_Init");
	load(library, api.runFrame, "SteamAPI_ManualDispatch_RunFrame");
	load(library, api.getNextCallback, "SteamAPI_ManualDispatch_GetNextCallback");
	load(library, api.freeLastCallback, "SteamAPI_ManualDispatch_FreeLastCallback");
	load(library, api.getCallResult, "SteamAPI_ManualDispatch_GetAPICallResult");

	// The versions change when the functions of an interface do.
	load(library, api.getUser, "SteamAPI_SteamUser_v023");
	load(library, api.getFriends, "SteamAPI_SteamFriends_v018");
	load(library, api.getSockets, "SteamAPI_SteamNetworkingSockets_SteamAPI_v013");
	load(library, api.getNetworkUtils, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004");
	load(library, api.getMatchmaking, "SteamAPI_SteamMatchmaking_v009");
	load(library, api.getUserStats, "SteamAPI_SteamUserStats_v013");
	load(library, api.getUtils, "SteamAPI_SteamUtils_v011");
	load(library, api.getApps, "SteamAPI_SteamApps_v009");

	load(library, api.getSteamId, "SteamAPI_ISteamUser_GetSteamID");
	load(library, api.getPersonaName, "SteamAPI_ISteamFriends_GetPersonaName");
	load(library, api.getFriendName, "SteamAPI_ISteamFriends_GetFriendPersonaName");
	load(library, api.getFriendState, "SteamAPI_ISteamFriends_GetFriendPersonaState");
	load(library, api.getFriendCount, "SteamAPI_ISteamFriends_GetFriendCount");
	load(library, api.getFriend, "SteamAPI_ISteamFriends_GetFriendByIndex");
	load(library, api.openOverlay, "SteamAPI_ISteamFriends_ActivateGameOverlay");
	load(library, api.openOverlayURL, "SteamAPI_ISteamFriends_ActivateGameOverlayToWebPage");
	load(library, api.openInviteDialog, "SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog");
	load(library, api.setPresence, "SteamAPI_ISteamFriends_SetRichPresence");
	load(library, api.clearPresence, "SteamAPI_ISteamFriends_ClearRichPresence");

	load(library, api.getAppId, "SteamAPI_ISteamUtils_GetAppID");
	load(library, api.isOverlayEnabled, "SteamAPI_ISteamUtils_IsOverlayEnabled");
	load(library, api.getLanguage, "SteamAPI_ISteamApps_GetCurrentGameLanguage");
	load(library, api.isDLCInstalled, "SteamAPI_ISteamApps_BIsDlcInstalled");

	load(library, api.getAchievementCount, "SteamAPI_ISteamUserStats_GetNumAchievements");
	load(library, api.getAchievementName, "SteamAPI_ISteamUserStats_GetAchievementName");
	load(library, api.getAchievement, "SteamAPI_ISteamUserStats_GetAchievement");
	load(library, api.setAchievement, "SteamAPI_ISteamUserStats_SetAchievement");
	load(library, api.getIntStat, "SteamAPI_ISteamUserStats_GetStatInt32");
	load(library, api.getFloatStat, "SteamAPI_ISteamUserStats_GetStatFloat");
	load(library, api.setIntStat, "SteamAPI_ISteamUserStats_SetStatInt32");
	load(library, api.setFloatStat, "SteamAPI_ISteamUserStats_SetStatFloat");
	load(library, api.storeStats, "SteamAPI_ISteamUserStats_StoreStats");
	load(library, api.resetStats, "SteamAPI_ISteamUserStats_ResetAllStats");

	load(library, api.createLobby, "SteamAPI_ISteamMatchmaking_CreateLobby");
	load(library, api.joinLobby, "SteamAPI_ISteamMatchmaking_JoinLobby");
	load(library, api.leaveLobby, "SteamAPI_ISteamMatchmaking_LeaveLobby");
	load(library, api.requestLobbyList, "SteamAPI_ISteamMatchmaking_RequestLobbyList");
	load(library, api.addStringFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter");
	load(library, api.addDistanceFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter");
	load(library, api.addSlotsFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListFilterSlotsAvailable");
	load(library, api.getLobby, "SteamAPI_ISteamMatchmaking_GetLobbyByIndex");
	load(library, api.getMemberCount, "SteamAPI_ISteamMatchmaking_GetNumLobbyMembers");
	load(library, api.getMember, "SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex");
	load(library, api.getMemberLimit, "SteamAPI_ISteamMatchmaking_GetLobbyMemberLimit");
	load(library, api.getLobbyOwner, "SteamAPI_ISteamMatchmaking_GetLobbyOwner");
	load(library, api.getLobbyData, "SteamAPI_ISteamMatchmaking_GetLobbyData");
	load(library, api.setLobbyData, "SteamAPI_ISteamMatchmaking_SetLobbyData");
	load(library, api.getLobbyDataCount, "SteamAPI_ISteamMatchmaking_GetLobbyDataCount");
	load(library, api.getLobbyDataByIndex, "SteamAPI_ISteamMatchmaking_GetLobbyDataByIndex");
	load(library, api.setLobbyJoinable, "SteamAPI_ISteamMatchmaking_SetLobbyJoinable");
	load(library, api.inviteToLobby, "SteamAPI_ISteamMatchmaking_InviteUserToLobby");

	load(library, api.initRelayNetworkAccess, "SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess");
	load(library, api.allocateMessage, "SteamAPI_ISteamNetworkingUtils_AllocateMessage");
	load(library, api.releaseMessage, "SteamAPI_SteamNetworkingMessage_t_Release");

	load(library, api.createListenSocketP2P, "SteamAPI_ISteamNetworkingSockets_CreateListenSocketP2P");
	load(library, api.connectP2P, "SteamAPI_ISteamNetworkingSockets_ConnectP2P");
	load(library, api.acceptConnection, "SteamAPI_ISteamNetworkingSockets_AcceptConnection");
	load(library, api.closeConnection, "SteamAPI_ISteamNetworkingSockets_CloseConnection");
	load(library, api.closeListenSocket, "SteamAPI_ISteamNetworkingSockets_CloseListenSocket");
	load(library, api.getConnectionInfo, "SteamAPI_ISteamNetworkingSockets_GetConnectionInfo");
	load(library, api.configureConnectionLanes, "SteamAPI_ISteamNetworkingSockets_ConfigureConnectionLanes");
	load(library, api.sendMessages, "SteamAPI_ISteamNetworkingSockets_SendMessages");
	load(library, api.flushMessages, "SteamAPI_ISteamNetworkingSockets_FlushMessagesOnConnection");
	load(library, api.createPollGroup, "SteamAPI_ISteamNetworkingSockets_CreatePollGroup");
	load(library, api.destroyPollGroup, "SteamAPI_ISteamNetworkingSockets_DestroyPollGroup");
	load(library, api.setConnectionPollGroup, "SteamAPI_ISteamNetworkingSockets_SetConnectionPollGroup");
	load(library, api.receiveMessages, "SteamAPI_ISteamNetworkingSockets_ReceiveMessagesOnPollGroup");
	load(library, api.runSocketCallbacks, "SteamAPI_ISteamNetworkingSockets_RunCallbacks");
}

namespace
{

struct Loader
{
	Api api = {};
	std::string error;

	Loader()
	{
		SDL_SharedObject *library = nullptr;
		try
		{
			library = openLibrary();
			loadAll(library, api);
		}
		catch (const std::exception &e)
		{
			error = e.what();
			if (library)
				SDL_UnloadObject(library);
		}
	}
};

}

const Api &getApi()
{
	static const Loader loader;
	if (!loader.error.empty())
		throw love::Exception("%s", loader.error.c_str());
	return loader.api;
}

}
}
