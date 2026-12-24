#pragma once

#include <cstdint>

namespace fervor
{
namespace steam
{

// The parts of the C interface of the Steamworks library that the engine uses.
// The library is loaded when the program runs, so building the engine does not
// need the Steamworks SDK. The layouts and values have to match the SDK.

enum ConnectionState
{
	STATE_CONNECTING = 1,
	STATE_CONNECTED = 3,
	STATE_CLOSED_BY_PEER = 4,
	STATE_PROBLEM_DETECTED_LOCALLY = 5,
};

enum ConfigName
{
	CONFIG_SEND_BUFFER_SIZE = 9,
	CONFIG_TIMEOUT_INITIAL = 24,
	CONFIG_TIMEOUT_CONNECTED = 25,
	CONFIG_CONNECTION_USER_DATA = 40,
	CONFIG_CALLBACK_STATUS_CHANGED = 201,
};

enum ConfigType
{
	CONFIG_INT32 = 1,
	CONFIG_INT64 = 2,
	CONFIG_POINTER = 5,
};

enum CallbackType
{
	CALLBACK_SERVERS_DISCONNECTED = 103,
	CALLBACK_PERSONA_CHANGED = 304,
	CALLBACK_OVERLAY_ACTIVATED = 331,
	CALLBACK_JOIN_REQUESTED = 333,
	CALLBACK_LOBBY_ENTERED = 504,
	CALLBACK_LOBBY_DATA_UPDATED = 505,
	CALLBACK_LOBBY_CHAT_UPDATED = 506,
	CALLBACK_LOBBY_LIST = 510,
	CALLBACK_LOBBY_KICKED = 512,
	CALLBACK_LOBBY_CREATED = 513,
	CALLBACK_CALL_COMPLETED = 703,
};

enum LobbyType
{
	LOBBY_PRIVATE = 0,
	LOBBY_FRIENDS = 1,
	LOBBY_PUBLIC = 2,
};

enum LobbyDistance
{
	DISTANCE_DEFAULT = 1,
	DISTANCE_FAR = 2,
	DISTANCE_WORLDWIDE = 3,
};

constexpr int LOBBY_COMPARISON_EQUAL = 0;
constexpr uint32_t LOBBY_ENTER_SUCCESS = 1;
constexpr uint32_t MEMBER_ENTERED = 1;
constexpr int MAX_LOBBY_KEY_LENGTH = 255;
constexpr int MAX_LOBBY_VALUE_LENGTH = 8192;
constexpr int FRIEND_FLAG_IMMEDIATE = 4;
constexpr int PERSONA_OFFLINE = 0;
// A name changed, or became known.
constexpr int PERSONA_NAME_CHANGES = 0x0001 | 0x0400;
constexpr int RESULT_OK = 1;
constexpr int RESULT_LIMIT_EXCEEDED = 25;
constexpr int SEND_UNRELIABLE = 0;
constexpr int SEND_RELIABLE = 8;
constexpr int MAX_MESSAGE_SIZE = 512 * 1024;
constexpr int MAX_ERROR_LENGTH = 1024;
constexpr int IDENTITY_STEAM_ID = 16;

#pragma pack(push, 1)

struct Identity
{
	int32_t type;
	int32_t size;
	union
	{
		uint64_t steamId;
		uint8_t data[128];
	};
};

#pragma pack(pop)

#ifdef _WIN32
#pragma pack(push, 8)
#else
#pragma pack(push, 4)
#endif

struct ConnectionInfo
{
	Identity remote;
	int64_t userData;
	uint32_t listenSocket;
	uint8_t remoteAddress[18];
	uint16_t padding;
	uint32_t remoteLocation;
	uint32_t relayLocation;
	int32_t state;
	int32_t endReason;
	char endMessage[128];
	char description[128];
	int32_t flags;
	uint32_t reserved[63];
};

struct StatusChanged
{
	uint32_t connection;
	ConnectionInfo info;
	int32_t oldState;
};

struct Callback
{
	int32_t user;
	int32_t type;
	uint8_t *data;
	int32_t size;
};

struct CallCompleted
{
	uint64_t call;
	int32_t type;
	uint32_t size;
};

struct PersonaChanged
{
	uint64_t player;
	int32_t changes;
};

struct OverlayActivated
{
	uint8_t active;
	bool userInitiated;
	uint32_t appId;
	uint32_t processId;
};

struct JoinRequested
{
	uint64_t lobby;
	uint64_t player;
};

struct LobbyCreated
{
	int32_t result;
	uint64_t lobby;
};

struct LobbyEntered
{
	uint64_t lobby;
	uint32_t permissions;
	bool locked;
	uint32_t response;
};

struct LobbyList
{
	uint32_t count;
};

struct LobbyDataUpdated
{
	uint64_t lobby;
	uint64_t member;
	uint8_t success;
};

struct LobbyChatUpdated
{
	uint64_t lobby;
	uint64_t member;
	uint64_t cause;
	uint32_t change;
};

struct LobbyKicked
{
	uint64_t lobby;
	uint64_t cause;
	uint8_t disconnected;
};

#pragma pack(pop)

struct NetworkMessage
{
	void *data;
	int32_t size;
	uint32_t connection;
	Identity peer;
	int64_t connectionUserData;
	int64_t timeReceived;
	int64_t number;
	void (*freeData)(NetworkMessage *);
	void (*release)(NetworkMessage *);
	int32_t channel;
	int32_t flags;
	int64_t userData;
	uint16_t lane;
	uint16_t padding;
};

struct ConfigValue
{
	int32_t name;
	int32_t type;
	union
	{
		int32_t int32;
		int64_t int64;
		void *pointer;
	};
};

struct User;
struct Friends;
struct Sockets;
struct NetworkUtils;
struct Matchmaking;
struct UserStats;
struct Utils;
struct Apps;

struct Api
{
	int (*init)(char *error);
	void (*shutdown)();
	bool (*restartIfNecessary)(uint32_t appId);

	int32_t (*getPipe)();
	void (*initDispatch)();
	void (*runFrame)(int32_t pipe);
	bool (*getNextCallback)(int32_t pipe, Callback *callback);
	void (*freeLastCallback)(int32_t pipe);
	bool (*getCallResult)(int32_t pipe, uint64_t call, void *data, int size, int type, bool *failed);

	User *(*getUser)();
	Friends *(*getFriends)();
	Sockets *(*getSockets)();
	NetworkUtils *(*getNetworkUtils)();
	Matchmaking *(*getMatchmaking)();
	UserStats *(*getUserStats)();
	Utils *(*getUtils)();
	Apps *(*getApps)();

	uint64_t (*getSteamId)(User *);
	const char *(*getPersonaName)(Friends *);
	const char *(*getFriendName)(Friends *, uint64_t id);
	int (*getFriendState)(Friends *, uint64_t id);
	int (*getFriendCount)(Friends *, int flags);
	uint64_t (*getFriend)(Friends *, int index, int flags);
	void (*openOverlay)(Friends *, const char *page);
	void (*openOverlayURL)(Friends *, const char *url, int mode);
	void (*openInviteDialog)(Friends *, uint64_t lobby);
	bool (*setPresence)(Friends *, const char *key, const char *value);
	void (*clearPresence)(Friends *);

	uint32_t (*getAppId)(Utils *);
	bool (*isOverlayEnabled)(Utils *);
	const char *(*getLanguage)(Apps *);
	bool (*isDLCInstalled)(Apps *, uint32_t appId);

	uint32_t (*getAchievementCount)(UserStats *);
	const char *(*getAchievementName)(UserStats *, uint32_t index);
	bool (*getAchievement)(UserStats *, const char *name, bool *achieved);
	bool (*setAchievement)(UserStats *, const char *name);
	bool (*getIntStat)(UserStats *, const char *name, int32_t *value);
	bool (*getFloatStat)(UserStats *, const char *name, float *value);
	bool (*setIntStat)(UserStats *, const char *name, int32_t value);
	bool (*setFloatStat)(UserStats *, const char *name, float value);
	bool (*storeStats)(UserStats *);
	bool (*resetStats)(UserStats *, bool achievements);

	uint64_t (*createLobby)(Matchmaking *, int type, int maxMembers);
	uint64_t (*joinLobby)(Matchmaking *, uint64_t lobby);
	void (*leaveLobby)(Matchmaking *, uint64_t lobby);
	uint64_t (*requestLobbyList)(Matchmaking *);
	void (*addStringFilter)(Matchmaking *, const char *key, const char *value, int comparison);
	void (*addDistanceFilter)(Matchmaking *, int distance);
	void (*addSlotsFilter)(Matchmaking *, int slots);
	uint64_t (*getLobby)(Matchmaking *, int index);
	int (*getMemberCount)(Matchmaking *, uint64_t lobby);
	uint64_t (*getMember)(Matchmaking *, uint64_t lobby, int index);
	int (*getMemberLimit)(Matchmaking *, uint64_t lobby);
	uint64_t (*getLobbyOwner)(Matchmaking *, uint64_t lobby);
	const char *(*getLobbyData)(Matchmaking *, uint64_t lobby, const char *key);
	bool (*setLobbyData)(Matchmaking *, uint64_t lobby, const char *key, const char *value);
	int (*getLobbyDataCount)(Matchmaking *, uint64_t lobby);
	bool (*getLobbyDataByIndex)(Matchmaking *, uint64_t lobby, int index, char *key, int keySize, char *value, int valueSize);
	bool (*setLobbyJoinable)(Matchmaking *, uint64_t lobby, bool joinable);
	bool (*inviteToLobby)(Matchmaking *, uint64_t lobby, uint64_t player);

	void (*initRelayNetworkAccess)(NetworkUtils *);
	NetworkMessage *(*allocateMessage)(NetworkUtils *, int size);
	void (*releaseMessage)(NetworkMessage *);

	uint32_t (*createListenSocketP2P)(Sockets *, int port, int optionCount, const ConfigValue *options);
	uint32_t (*connectP2P)(Sockets *, const Identity *identity, int port, int optionCount, const ConfigValue *options);
	int (*acceptConnection)(Sockets *, uint32_t connection);
	bool (*closeConnection)(Sockets *, uint32_t connection, int reason, const char *message, bool linger);
	bool (*closeListenSocket)(Sockets *, uint32_t socket);
	bool (*getConnectionInfo)(Sockets *, uint32_t connection, ConnectionInfo *info);
	int (*configureConnectionLanes)(Sockets *, uint32_t connection, int count, const int *priorities, const uint16_t *weights);
	void (*sendMessages)(Sockets *, int count, NetworkMessage **messages, int64_t *results, bool deleteFailed);
	int (*flushMessages)(Sockets *, uint32_t connection);
	uint32_t (*createPollGroup)(Sockets *);
	bool (*destroyPollGroup)(Sockets *, uint32_t group);
	bool (*setConnectionPollGroup)(Sockets *, uint32_t connection, uint32_t group);
	int (*receiveMessages)(Sockets *, uint32_t group, NetworkMessage **messages, int maximum);
	void (*runSocketCallbacks)(Sockets *);
};

// Returns the functions of the library, which is loaded by the first call. Throws
// if it cannot be used.
const Api &getApi();
// Throws if Steam was not started.
const Api &getStartedApi();

}
}
