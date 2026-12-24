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

struct Api
{
	int (*init)(char *error);
	void (*shutdown)();
	void (*runCallbacks)();

	User *(*getUser)();
	Friends *(*getFriends)();
	Sockets *(*getSockets)();
	NetworkUtils *(*getNetworkUtils)();

	uint64_t (*getSteamId)(User *);
	const char *(*getPersonaName)(Friends *);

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

}
}
