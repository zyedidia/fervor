#pragma once

#include "network.h"

#include <steam/isteamnetworkingsockets.h>
#include <steam/isteamnetworkingutils.h>

#include <map>

namespace fervor
{
namespace network
{

// Uses Valve's networking interface, which is the same in the Steamworks SDK and
// the open source GameNetworkingSockets library.
class SteamSockets : public Transport
{
public:
	using Options = std::vector<SteamNetworkingConfigValue_t>;

	SteamSockets(ISteamNetworkingSockets *sockets, ISteamNetworkingUtils *utils, const TransportSettings &settings);
	~SteamSockets();

	// The function creates a socket with the options.
	void listen(const std::string &address, const std::function<HSteamListenSocket(const Options &)> &create);
	void connect(const std::function<HSteamNetConnection(const Options &)> &create);

	void update(Handler &handler) override;
	void send(ConnectionId connection, const void *data, size_t size, Delivery delivery, int channel) override;
	void close(ConnectionId connection) override;
	void release(ConnectionId connection) override;
	void flush() override;
	std::string getAddress() const override { return address; }

private:
	struct Connection
	{
		std::string address;
		bool opened = false;
		bool connected = false;
		bool ended = false;
		std::string error;
	};

	// Events are only stored when they happen, because that can be in any thread.
	struct Inbox;

	Options getOptions() const;
	static void onStatusChanged(SteamNetConnectionStatusChangedCallback_t *event);
	void handleStatus(const SteamNetConnectionStatusChangedCallback_t &event);
	void add(HSteamNetConnection connection);
	static void open(Connection &connection, const SteamNetConnectionInfo_t &info);

	ISteamNetworkingSockets *sockets;
	ISteamNetworkingUtils *utils;
	TransportSettings settings;
	std::string address;
	std::shared_ptr<Inbox> inbox;
	HSteamListenSocket listenSocket = k_HSteamListenSocket_Invalid;
	HSteamNetPollGroup pollGroup = k_HSteamNetPollGroup_Invalid;
	int64 inboxId = 0;
	double lastClosed = -1;
	std::map<HSteamNetConnection, Connection> connections;
};

}
}
