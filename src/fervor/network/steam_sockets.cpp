#ifdef FERVOR_STEAM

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
static constexpr int32 MAX_QUEUE = 16 * 1024 * 1024;
// Limits the time that one update can take.
static constexpr int MAX_RECEIVED = 10000;

struct SteamSockets::Inbox
{
	std::mutex mutex;
	std::vector<SteamNetConnectionStatusChangedCallback_t> events;
};

namespace
{

// The inboxes of the transports. The keys are the user data of connections, which
// accepted connections get from the listen socket.
std::mutex inboxesMutex;
std::map<int64, std::shared_ptr<void>> inboxes;
int64 lastInbox = 0;

// The interface has a parameter in some versions that decides whether messages
// are deleted if they cannot be sent. The others always delete them.
template <typename Sockets>
auto sendMessage(Sockets *sockets, SteamNetworkingMessage_t *message, int64 *result, int) -> decltype(sockets->SendMessages(1, &message, result, true))
{
	return sockets->SendMessages(1, &message, result, true);
}

template <typename Sockets>
void sendMessage(Sockets *sockets, SteamNetworkingMessage_t *message, int64 *result, long)
{
	sockets->SendMessages(1, &message, result);
}

}

SteamSockets::SteamSockets(ISteamNetworkingSockets *sockets, ISteamNetworkingUtils *utils, const TransportSettings &settings)
	: sockets(sockets)
	, utils(utils)
	, settings(settings)
	, inbox(std::make_shared<Inbox>())
{
	if (settings.maxPacketSize > (size_t) k_cbMaxSteamNetworkingSocketsMessageSizeSend)
		throw love::Exception("The maximum message size is too large for Steam.");
	pollGroup = sockets->CreatePollGroup();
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
	if (listenSocket != k_HSteamListenSocket_Invalid && lastClosed >= 0 && love::timer::Timer::getTime() - lastClosed < 1)
		love::sleep(100);
	if (listenSocket != k_HSteamListenSocket_Invalid)
		sockets->CloseListenSocket(listenSocket);
	sockets->DestroyPollGroup(pollGroup);
}

SteamSockets::Options SteamSockets::getOptions() const
{
	auto timeout = (int32) (settings.timeout * 1000);
	Options options(5);
	options[0].SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged, (void *) onStatusChanged);
	options[1].SetInt64(k_ESteamNetworkingConfig_ConnectionUserData, inboxId);
	options[2].SetInt32(k_ESteamNetworkingConfig_TimeoutInitial, timeout);
	options[3].SetInt32(k_ESteamNetworkingConfig_TimeoutConnected, timeout);
	options[4].SetInt32(k_ESteamNetworkingConfig_SendBufferSize, MAX_QUEUE);
	return options;
}

void SteamSockets::listen(const std::string &address, const std::function<HSteamListenSocket(const Options &)> &create)
{
	this->address = address;
	listenSocket = create(getOptions());
	if (listenSocket == k_HSteamListenSocket_Invalid)
		throw love::Exception("Could not listen at the Steam address.");
}

void SteamSockets::connect(const std::function<HSteamNetConnection(const Options &)> &create)
{
	HSteamNetConnection connection = create(getOptions());
	if (connection == k_HSteamNetConnection_Invalid)
		throw love::Exception("Could not connect to the Steam address.");
	add(connection);
}

void SteamSockets::add(HSteamNetConnection connection)
{
	connections[connection];
	sockets->SetConnectionPollGroup(connection, pollGroup);
	sockets->ConfigureConnectionLanes(connection, CHANNEL_COUNT, nullptr, nullptr);
}

void SteamSockets::onStatusChanged(SteamNetConnectionStatusChangedCallback_t *event)
{
	// This must not call Steam while it holds a lock.
	std::shared_ptr<Inbox> inbox;
	{
		std::lock_guard<std::mutex> lock(inboxesMutex);
		auto it = inboxes.find(event->m_info.m_nUserData);
		if (it == inboxes.end())
			return;
		inbox = std::static_pointer_cast<Inbox>(it->second);
	}
	std::lock_guard<std::mutex> lock(inbox->mutex);
	inbox->events.push_back(*event);
}

void SteamSockets::open(Connection &connection, const SteamNetConnectionInfo_t &info)
{
	connection.opened = true;
	if (uint64 id = info.m_identityRemote.GetSteamID64())
		connection.address = std::to_string(id);
	else
		connection.address = info.m_szConnectionDescription;
}

void SteamSockets::handleStatus(const SteamNetConnectionStatusChangedCallback_t &event)
{
	auto it = connections.find(event.m_hConn);
	switch (event.m_info.m_eState)
	{
	case k_ESteamNetworkingConnectionState_Connecting:
		if (it != connections.end() || event.m_info.m_hListenSocket == k_HSteamListenSocket_Invalid)
			break;
		if ((int) connections.size() >= settings.maxConnections || sockets->AcceptConnection(event.m_hConn) != k_EResultOK)
			sockets->CloseConnection(event.m_hConn, 0, nullptr, false);
		else
			add(event.m_hConn);
		break;
	case k_ESteamNetworkingConnectionState_Connected:
		if (it == connections.end())
			break;
		open(it->second, event.m_info);
		break;
	case k_ESteamNetworkingConnectionState_ClosedByPeer:
	case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
		if (it == connections.end())
			break;
		it->second.ended = true;
		it->second.error = event.m_info.m_szEndDebug;
		break;
	default:
		break;
	}
}

void SteamSockets::update(Handler &handler)
{
	sockets->RunCallbacks();
	std::vector<SteamNetConnectionStatusChangedCallback_t> events;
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

	SteamNetworkingMessage_t *messages[64];
	for (int received = 0; received < MAX_RECEIVED; received += 64)
	{
		int count = sockets->ReceiveMessagesOnPollGroup(pollGroup, messages, 64);
		if (count <= 0)
			break;
		for (int i = 0; i < count; i++)
		{
			auto it = connections.find(messages[i]->m_conn);
			// Messages can arrive before the event that tells about the connection.
			SteamNetConnectionInfo_t info;
			if (it != connections.end() && !it->second.connected && sockets->GetConnectionInfo(it->first, &info))
			{
				open(it->second, info);
				it->second.connected = true;
				handler.connected(it->first, it->second.address);
			}
			if (it != connections.end() && it->second.connected)
				handler.received(it->first, messages[i]->m_pData, (size_t) messages[i]->m_cbSize);
			messages[i]->Release();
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
		sockets->CloseConnection(it->first, 0, nullptr, false);
		it = connections.erase(it);
	}
}

void SteamSockets::send(ConnectionId connection, const void *data, size_t size, Delivery delivery, int channel)
{
	SteamNetworkingMessage_t *message = utils->AllocateMessage((int) size);
	std::memcpy(message->m_pData, data, size);
	message->m_conn = connection;
	message->m_idxLane = (uint16) channel;
	message->m_nFlags = delivery == Delivery::Reliable ? k_nSteamNetworkingSend_Reliable : k_nSteamNetworkingSend_Unreliable;
	int64 result = 0;
	sendMessage(sockets, message, &result, 0);
	auto it = connections.find(connection);
	if (result < 0 && delivery == Delivery::Reliable && it != connections.end() && !it->second.ended)
	{
		it->second.ended = true;
		it->second.error = result == -(int64) k_EResultLimitExceeded ? "The other side receives too slowly." : "The connection was closed.";
	}
}

void SteamSockets::close(ConnectionId connection)
{
	if (connections.erase(connection) == 0)
		return;
	sockets->CloseConnection(connection, 0, nullptr, true);
	lastClosed = love::timer::Timer::getTime();
}

void SteamSockets::release(ConnectionId connection)
{
	if (connections.erase(connection) > 0)
		sockets->CloseConnection(connection, 0, nullptr, false);
}

void SteamSockets::flush()
{
	for (auto &connection : connections)
		sockets->FlushMessagesOnConnection(connection.first);
}

}
}

#endif
