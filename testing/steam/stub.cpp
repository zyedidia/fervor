#include "stub.h"

#include "fervor/steam_api.h"

#include <cstring>
#include <deque>
#include <utility>
#include <vector>

// A library with the functions of Steam that the engine loads. It records calls
// about lobbies, and the test decides about their results.

using namespace fervor::steam;

#define EXPORT extern "C" STUB_API
#define UNUSED(NAME) EXPORT uint64_t NAME() { return 0; }
#define INTERFACE(NAME) EXPORT void *NAME() { static int instance; return &instance; }

namespace
{

struct Event
{
	int type;
	std::vector<uint8_t> data;
	std::vector<uint8_t> result;
	bool failed;
};

std::string calls;
std::deque<Event> events;
uint64_t lastCall = 0;
uint64_t owner = STUB_USER;
bool rejecting = false;

uint64_t addCall(const std::string &name)
{
	calls += name + " ";
	return rejecting ? 0 : ++lastCall;
}

template <typename T>
std::vector<uint8_t> toBytes(const T &value)
{
	std::vector<uint8_t> bytes(sizeof(T));
	std::memcpy(bytes.data(), &value, sizeof(T));
	return bytes;
}

}

std::string stubTakeCalls() { return std::exchange(calls, ""); }
uint64_t stubGetLastCall() { return lastCall; }
void stubSetOwner(uint64_t id) { owner = id; }
void stubSetRejecting(bool value) { rejecting = value; }

void stubSend(int type, const void *data, size_t size)
{
	auto bytes = (const uint8_t *) data;
	events.push_back({type, {bytes, bytes + size}, {}, false});
}

void stubComplete(uint64_t call, int type, const void *data, size_t size)
{
	auto bytes = (const uint8_t *) data;
	CallCompleted completed = {call, type, (uint32_t) size};
	events.push_back({CALLBACK_CALL_COMPLETED, toBytes(completed), {bytes, bytes + (data ? size : 0)}, data == nullptr});
}

EXPORT int SteamAPI_InitFlat(char *) { return 0; }
EXPORT void SteamAPI_Shutdown() { calls += "shutdown "; }
EXPORT int32_t SteamAPI_GetHSteamPipe() { return 1; }

EXPORT bool SteamAPI_ManualDispatch_GetNextCallback(int32_t, Callback *callback)
{
	if (events.empty())
		return false;
	Event &event = events.front();
	*callback = {1, event.type, event.data.data(), (int32_t) event.data.size()};
	return true;
}

EXPORT void SteamAPI_ManualDispatch_FreeLastCallback(int32_t) { events.pop_front(); }

EXPORT bool SteamAPI_ManualDispatch_GetAPICallResult(int32_t, uint64_t, void *data, int, int, bool *failed)
{
	const Event &event = events.front();
	*failed = event.failed;
	if (!event.failed)
		std::memcpy(data, event.result.data(), event.result.size());
	return true;
}

EXPORT uint64_t SteamAPI_ISteamUser_GetSteamID(void *) { return STUB_USER; }

EXPORT const char *SteamAPI_ISteamFriends_GetFriendPersonaName(void *, uint64_t id)
{
	return id == STUB_USER ? "me" : "other";
}

EXPORT uint64_t SteamAPI_ISteamMatchmaking_CreateLobby(void *, int, int) { return addCall("create"); }
EXPORT uint64_t SteamAPI_ISteamMatchmaking_JoinLobby(void *, uint64_t id) { return addCall("join" + std::to_string(id)); }
EXPORT void SteamAPI_ISteamMatchmaking_LeaveLobby(void *, uint64_t id) { calls += "leave" + std::to_string(id) + " "; }
EXPORT uint64_t SteamAPI_ISteamMatchmaking_RequestLobbyList(void *) { return addCall("list"); }
EXPORT bool SteamAPI_ISteamMatchmaking_SetLobbyData(void *, uint64_t, const char *key, const char *) { return std::strcmp(key, "refused") != 0; }
EXPORT uint64_t SteamAPI_ISteamMatchmaking_GetLobbyOwner(void *, uint64_t) { return owner; }
EXPORT int SteamAPI_ISteamMatchmaking_GetNumLobbyMembers(void *, uint64_t) { return 2; }
EXPORT uint64_t SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex(void *, uint64_t, int index) { return index == 0 ? STUB_USER : STUB_OTHER; }

INTERFACE(SteamAPI_SteamUser_v023)
INTERFACE(SteamAPI_SteamFriends_v018)
INTERFACE(SteamAPI_SteamNetworkingSockets_SteamAPI_v013)
INTERFACE(SteamAPI_SteamNetworkingUtils_SteamAPI_v004)
INTERFACE(SteamAPI_SteamMatchmaking_v009)
INTERFACE(SteamAPI_SteamUserStats_v013)
INTERFACE(SteamAPI_SteamUtils_v011)
INTERFACE(SteamAPI_SteamApps_v009)

UNUSED(SteamAPI_RestartAppIfNecessary)
UNUSED(SteamAPI_ManualDispatch_Init)
UNUSED(SteamAPI_ManualDispatch_RunFrame)
UNUSED(SteamAPI_ISteamFriends_GetPersonaName)
UNUSED(SteamAPI_ISteamFriends_GetFriendPersonaState)
UNUSED(SteamAPI_ISteamFriends_GetFriendCount)
UNUSED(SteamAPI_ISteamFriends_GetFriendByIndex)
UNUSED(SteamAPI_ISteamFriends_ActivateGameOverlay)
UNUSED(SteamAPI_ISteamFriends_ActivateGameOverlayToWebPage)
UNUSED(SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog)
UNUSED(SteamAPI_ISteamFriends_SetRichPresence)
UNUSED(SteamAPI_ISteamFriends_ClearRichPresence)
UNUSED(SteamAPI_ISteamUtils_GetAppID)
UNUSED(SteamAPI_ISteamUtils_IsOverlayEnabled)
UNUSED(SteamAPI_ISteamApps_GetCurrentGameLanguage)
UNUSED(SteamAPI_ISteamApps_BIsDlcInstalled)
UNUSED(SteamAPI_ISteamUserStats_GetNumAchievements)
UNUSED(SteamAPI_ISteamUserStats_GetAchievementName)
UNUSED(SteamAPI_ISteamUserStats_GetAchievement)
UNUSED(SteamAPI_ISteamUserStats_SetAchievement)
UNUSED(SteamAPI_ISteamUserStats_GetStatInt32)
UNUSED(SteamAPI_ISteamUserStats_GetStatFloat)
UNUSED(SteamAPI_ISteamUserStats_SetStatInt32)
UNUSED(SteamAPI_ISteamUserStats_SetStatFloat)
UNUSED(SteamAPI_ISteamUserStats_StoreStats)
UNUSED(SteamAPI_ISteamUserStats_ResetAllStats)
UNUSED(SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter)
UNUSED(SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter)
UNUSED(SteamAPI_ISteamMatchmaking_AddRequestLobbyListFilterSlotsAvailable)
UNUSED(SteamAPI_ISteamMatchmaking_GetLobbyByIndex)
UNUSED(SteamAPI_ISteamMatchmaking_GetLobbyMemberLimit)
UNUSED(SteamAPI_ISteamMatchmaking_GetLobbyData)
UNUSED(SteamAPI_ISteamMatchmaking_GetLobbyDataCount)
UNUSED(SteamAPI_ISteamMatchmaking_GetLobbyDataByIndex)
UNUSED(SteamAPI_ISteamMatchmaking_SetLobbyJoinable)
UNUSED(SteamAPI_ISteamMatchmaking_InviteUserToLobby)
UNUSED(SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess)
UNUSED(SteamAPI_ISteamNetworkingUtils_AllocateMessage)
UNUSED(SteamAPI_SteamNetworkingMessage_t_Release)
UNUSED(SteamAPI_ISteamNetworkingSockets_CreateListenSocketP2P)
UNUSED(SteamAPI_ISteamNetworkingSockets_ConnectP2P)
UNUSED(SteamAPI_ISteamNetworkingSockets_AcceptConnection)
UNUSED(SteamAPI_ISteamNetworkingSockets_CloseConnection)
UNUSED(SteamAPI_ISteamNetworkingSockets_CloseListenSocket)
UNUSED(SteamAPI_ISteamNetworkingSockets_GetConnectionInfo)
UNUSED(SteamAPI_ISteamNetworkingSockets_ConfigureConnectionLanes)
UNUSED(SteamAPI_ISteamNetworkingSockets_SendMessages)
UNUSED(SteamAPI_ISteamNetworkingSockets_FlushMessagesOnConnection)
UNUSED(SteamAPI_ISteamNetworkingSockets_CreatePollGroup)
UNUSED(SteamAPI_ISteamNetworkingSockets_DestroyPollGroup)
UNUSED(SteamAPI_ISteamNetworkingSockets_SetConnectionPollGroup)
UNUSED(SteamAPI_ISteamNetworkingSockets_ReceiveMessagesOnPollGroup)
UNUSED(SteamAPI_ISteamNetworkingSockets_RunCallbacks)
