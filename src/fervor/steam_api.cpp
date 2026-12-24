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
	load(library, api.runCallbacks, "SteamAPI_RunCallbacks");

	// The versions change when the functions of an interface do.
	load(library, api.getUser, "SteamAPI_SteamUser_v023");
	load(library, api.getFriends, "SteamAPI_SteamFriends_v018");
	load(library, api.getSockets, "SteamAPI_SteamNetworkingSockets_SteamAPI_v013");
	load(library, api.getNetworkUtils, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004");

	load(library, api.getSteamId, "SteamAPI_ISteamUser_GetSteamID");
	load(library, api.getPersonaName, "SteamAPI_ISteamFriends_GetPersonaName");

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
