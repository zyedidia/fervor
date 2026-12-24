#include "../internal.h"

#include "steam_sockets.h"

#include "common/delay.h"
#include "timer/Timer.h"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace fervor
{
namespace network
{

// Limits the data that waits to be sent.
static constexpr int32_t MAX_QUEUE = 16 * 1024 * 1024;
// Limits the time that one update can take.
static constexpr int MAX_RECEIVED = 10000;

struct SteamSockets::Inbox
{
	std::mutex mutex;
	std::vector<steam::StatusChanged> events;
};

namespace
{

// The inboxes of the transports. The keys are the user data of connections, which
// accepted connections get from the listen socket.
std::mutex inboxesMutex;
std::map<int64_t, std::shared_ptr<void>> inboxes;
int64_t lastInbox = 0;

}

SteamSockets::SteamSockets(const steam::Api &api, const TransportSettings &settings)
	: api(api)
	, sockets(api.getSockets())
	, utils(api.getNetworkUtils())
	, settings(settings)
	, inbox(std::make_shared<Inbox>())
{
	if (settings.maxPacketSize > (size_t) steam::MAX_MESSAGE_SIZE)
		throw love::Exception("The maximum message size is too large for Steam.");
	pollGroup = api.createPollGroup(sockets);
	std::lock_guard<std::mutex> lock(inboxesMutex);
	inboxes[inboxId = ++lastInbox] = inbox;
}

SteamSockets::~SteamSockets()
{
	{
		std::lock_guard<std::mutex> lock(inboxesMutex);
		inboxes.erase(inboxId);
	}
	while (!connections.empty())
		close(connections.begin()->first);
	// Closing the listen socket also ends the connections that are still sending
	// their last packets in the background.
	if (listenSocket != 0 && lastClosed >= 0 && love::timer::Timer::getTime() - lastClosed < 1)
		love::sleep(100);
	if (listenSocket != 0)
		api.closeListenSocket(sockets, listenSocket);
	api.destroyPollGroup(sockets, pollGroup);
}

std::vector<steam::ConfigValue> SteamSockets::getOptions() const
{
	auto timeout = (int32_t) (settings.timeout * 1000);
	std::vector<steam::ConfigValue> options(5);
	options[0].name = steam::CONFIG_CALLBACK_STATUS_CHANGED;
	options[0].type = steam::CONFIG_POINTER;
	options[0].pointer = (void *) onStatusChanged;
	options[1].name = steam::CONFIG_CONNECTION_USER_DATA;
	options[1].type = steam::CONFIG_INT64;
	options[1].int64 = inboxId;
	options[2].name = steam::CONFIG_TIMEOUT_INITIAL;
	options[2].type = steam::CONFIG_INT32;
	options[2].int32 = timeout;
	options[3].name = steam::CONFIG_TIMEOUT_CONNECTED;
	options[3].type = steam::CONFIG_INT32;
	options[3].int32 = timeout;
	options[4].name = steam::CONFIG_SEND_BUFFER_SIZE;
	options[4].type = steam::CONFIG_INT32;
	options[4].int32 = MAX_QUEUE;
	return options;
}

void SteamSockets::listen(const std::string &address, int port)
{
	this->address = address;
	std::vector<steam::ConfigValue> options = getOptions();
	listenSocket = api.createListenSocketP2P(sockets, port, (int) options.size(), options.data());
	if (listenSocket == 0)
		throw love::Exception("Could not listen at the Steam address.");
}

void SteamSockets::connect(uint64_t steamId, int port)
{
	steam::Identity identity = {};
	identity.type = steam::IDENTITY_STEAM_ID;
	identity.size = sizeof(identity.steamId);
	identity.steamId = steamId;
	std::vector<steam::ConfigValue> options = getOptions();
	uint32_t connection = api.connectP2P(sockets, &identity, port, (int) options.size(), options.data());
	if (connection == 0)
		throw love::Exception("Could not connect to the Steam address.");
	add(connection);
}

void SteamSockets::add(uint32_t connection)
{
	connections[connection];
	api.setConnectionPollGroup(sockets, connection, pollGroup);
	api.configureConnectionLanes(sockets, connection, CHANNEL_COUNT, nullptr, nullptr);
}

void SteamSockets::onStatusChanged(steam::StatusChanged *event)
{
	// This must not call Steam while it holds a lock.
	std::shared_ptr<Inbox> inbox;
	{
		std::lock_guard<std::mutex> lock(inboxesMutex);
		auto it = inboxes.find(event->info.userData);
		if (it == inboxes.end())
			return;
		inbox = std::static_pointer_cast<Inbox>(it->second);
	}
	std::lock_guard<std::mutex> lock(inbox->mutex);
	inbox->events.push_back(*event);
}

void SteamSockets::open(Connection &connection, const steam::ConnectionInfo &info)
{
	connection.opened = true;
	if (info.remote.type == steam::IDENTITY_STEAM_ID)
		connection.address = std::to_string(info.remote.steamId);
	else
		connection.address = info.description;
}

void SteamSockets::handleStatus(const steam::StatusChanged &event)
{
	auto it = connections.find(event.connection);
	switch (event.info.state)
	{
	case steam::STATE_CONNECTING:
		if (it != connections.end() || event.info.listenSocket == 0)
			break;
		if ((int) connections.size() >= settings.maxConnections || api.acceptConnection(sockets, event.connection) != steam::RESULT_OK)
			api.closeConnection(sockets, event.connection, 0, nullptr, false);
		else
			add(event.connection);
		break;
	case steam::STATE_CONNECTED:
		if (it == connections.end())
			break;
		open(it->second, event.info);
		break;
	case steam::STATE_CLOSED_BY_PEER:
	case steam::STATE_PROBLEM_DETECTED_LOCALLY:
		if (it == connections.end())
			break;
		it->second.ended = true;
		it->second.error = event.info.endMessage;
		break;
	default:
		break;
	}
}

void SteamSockets::update(Handler &handler)
{
	api.runSocketCallbacks(sockets);
	std::vector<steam::StatusChanged> events;
	{
		std::lock_guard<std::mutex> lock(inbox->mutex);
		events.swap(inbox->events);
	}
	for (const auto &event : events)
		handleStatus(event);

	for (auto &connection : connections)
	{
		if (connection.second.opened && !std::exchange(connection.second.connected, true))
			handler.connected(connection.first, connection.second.address);
	}

	steam::NetworkMessage *messages[64];
	for (int received = 0; received < MAX_RECEIVED; received += 64)
	{
		int count = api.receiveMessages(sockets, pollGroup, messages, 64);
		if (count <= 0)
			break;
		for (int i = 0; i < count; i++)
		{
			auto it = connections.find(messages[i]->connection);
			// Messages can arrive before the event that tells about the connection.
			steam::ConnectionInfo info;
			if (it != connections.end() && !it->second.connected && api.getConnectionInfo(sockets, it->first, &info))
			{
				open(it->second, info);
				it->second.connected = true;
				handler.connected(it->first, it->second.address);
			}
			if (it != connections.end() && it->second.connected)
				handler.received(it->first, messages[i]->data, (size_t) messages[i]->size);
			api.releaseMessage(messages[i]);
		}
	}

	for (auto it = connections.begin(); it != connections.end();)
	{
		if (!it->second.ended)
		{
			++it;
			continue;
		}
		handler.disconnected(it->first, it->second.error);
		api.closeConnection(sockets, it->first, 0, nullptr, false);
		it = connections.erase(it);
	}
}

void SteamSockets::send(ConnectionId connection, const void *data, size_t size, Delivery delivery, int channel)
{
	steam::NetworkMessage *message = api.allocateMessage(utils, (int) size);
	std::memcpy(message->data, data, size);
	message->connection = connection;
	message->lane = (uint16_t) channel;
	message->flags = delivery == Delivery::Reliable ? steam::SEND_RELIABLE : steam::SEND_UNRELIABLE;
	int64_t result = 0;
	api.sendMessages(sockets, 1, &message, &result, true);
	auto it = connections.find(connection);
	if (result < 0 && delivery == Delivery::Reliable && it != connections.end() && !it->second.ended)
	{
		it->second.ended = true;
		it->second.error = result == -steam::RESULT_LIMIT_EXCEEDED ? "The other side receives too slowly." : "The connection was closed.";
	}
}

void SteamSockets::close(ConnectionId connection)
{
	if (connections.erase(connection) == 0)
		return;
	api.closeConnection(sockets, connection, 0, nullptr, true);
	lastClosed = love::timer::Timer::getTime();
}

void SteamSockets::release(ConnectionId connection)
{
	if (connections.erase(connection) > 0)
		api.closeConnection(sockets, connection, 0, nullptr, false);
}

void SteamSockets::flush()
{
	for (auto &connection : connections)
		api.flushMessages(sockets, connection.first);
}

}
}
