#pragma once

#include "network.h"
#include "../steam_api.h"

#include <map>

namespace fervor
{
namespace network
{

// Uses the networking interface of Steam, which has to be started.
class SteamSockets : public Transport
{
public:
	SteamSockets(const steam::Api &api, const TransportSettings &settings);
	~SteamSockets();

	void listen(const std::string &address, int port);
	void connect(uint64_t steamId, int port);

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

	std::vector<steam::ConfigValue> getOptions() const;
	static void onStatusChanged(steam::StatusChanged *event);
	void handleStatus(const steam::StatusChanged &event);
	void add(uint32_t connection);
	static void open(Connection &connection, const steam::ConnectionInfo &info);

	const steam::Api &api;
	steam::Sockets *sockets;
	steam::NetworkUtils *utils;
	TransportSettings settings;
	std::string address;
	std::shared_ptr<Inbox> inbox;
	uint32_t listenSocket = 0;
	uint32_t pollGroup = 0;
	int64_t inboxId = 0;
	double lastClosed = -1;
	std::map<uint32_t, Connection> connections;
};

}
}
