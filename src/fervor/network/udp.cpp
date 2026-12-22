#include "../internal.h"

#include "network.h"

#ifndef LOVE_EMSCRIPTEN

#include "sockets.h"

#include "timer/Timer.h"

#include <algorithm>
#include <deque>
#include <map>

namespace fervor
{
namespace network
{

namespace
{

// Uses the ENet library, which adds connections and reliable messages to UDP.
class UDPTransport : public Transport
{
public:
	UDPTransport(const HostAddress &address, const TransportSettings &settings, bool listen)
		: settings(settings)
		, host(address.host)
	{
		initializeSockets();
		ENetAddress a = resolveAddress(address);
		// Peers that are disconnecting do not keep others from connecting.
		int peers = std::min<int>(listen ? settings.maxConnections * 2 : 1, ENET_PROTOCOL_MAXIMUM_PEER_ID);
		enet = enet_host_create(listen ? &a : nullptr, peers, ENET_CHANNEL_COUNT, 0, 0);
		if (!enet)
			throw love::Exception(listen ? "Could not listen at UDP port %d." : "Could not create a UDP socket for port %d.", address.port);
		enet->maximumPacketSize = settings.maxPacketSize;
		// Limits the memory that the other side can make this one use.
		// The second part is for unreliable packets with missing fragments, which wait
		// until there are newer ones.
		enet->maximumWaitingData = std::max(settings.maxPacketSize * 4, MIN_WAITING_DATA) + settings.maxPacketSize * CHANNEL_COUNT * 2;

		if (listen)
			return;
		ENetPeer *peer = enet_host_connect(enet, &a, ENET_CHANNEL_COUNT, 0);
		if (!peer)
		{
			enet_host_destroy(enet);
			throw love::Exception("Could not connect to %s.", address.host.c_str());
		}
		add(peer);
	}

	~UDPTransport()
	{
		// Disconnecting with ENet here could discard the last packets on the other
		// side, which already tell it that the connection was closed.
		enet_host_destroy(enet);
	}

	void update(Handler &handler) override
	{
		ENetEvent event;
		for (int i = 0; i < MAX_EVENTS && enet_host_service(enet, &event, 0) > 0; i++)
		{
			ConnectionId id = getId(event.peer);
			switch (event.type)
			{
			case ENET_EVENT_TYPE_CONNECT:
				if (!id && (int) peers.size() >= settings.maxConnections)
				{
					enet_peer_disconnect_now(event.peer, 0);
					break;
				}
				if (!id)
					id = add(event.peer);
				handler.connected(id, toString(event.peer->address));
				break;
			case ENET_EVENT_TYPE_DISCONNECT:
				event.peer->data = nullptr;
				removeClosing(event.peer);
				if (id)
				{
					peers.erase(id);
					handler.disconnected(id, "The connection was closed or could not be made.");
				}
				break;
			case ENET_EVENT_TYPE_RECEIVE:
				if (id)
					handler.received(id, event.packet->data, event.packet->dataLength);
				enet_packet_destroy(event.packet);
				break;
			default:
				break;
			}
		}

		for (auto it = peers.begin(); it != peers.end();)
		{
			Peer &peer = it->second;
			sendWaiting(peer);
			if (std::exchange(peer.receivedData, peer.enet->incomingDataTotal) != peer.enet->incomingDataTotal)
				handler.active(it->first);
			// Large amounts of data are fine as long as they arrive in time.
			bool isSlow = peer.waitingSize > MAX_QUEUE && getTime() - peer.waiting.front().time > settings.timeout;
			// ENet does not notice if the other side only acknowledges some packets.
			if (!isSlow && getTimeWithoutProgress(peer) < settings.timeout * MAX_TIMEOUTS)
			{
				++it;
				continue;
			}
			peer.enet->data = nullptr;
			enet_peer_disconnect_now(peer.enet, 0);
			handler.disconnected(it->first, "The other side receives too slowly.");
			it = peers.erase(it);
		}

		for (auto it = closing.begin(); it != closing.end();)
			it = updateClosing(*it) ? closing.erase(it) : std::next(it);
	}

	void send(ConnectionId connection, const void *data, size_t size, Delivery delivery, int channel) override
	{
		auto it = peers.find(connection);
		if (it == peers.end())
			return;
		Peer &peer = it->second;
		if (delivery == Delivery::Unreliable)
		{
			ENetPacket *packet = enet_packet_create(data, size, ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT);
			sendPacket(peer, packet, channel + CHANNEL_COUNT);
			return;
		}

		auto bytes = static_cast<const uint8_t *>(data);
		peer.waiting.push_back({Message(bytes, bytes + size), channel, getTime()});
		peer.waitingSize += size + sizeof(WaitingPacket);
		sendWaiting(peer);
	}

	void close(ConnectionId connection) override
	{
		auto it = peers.find(connection);
		if (it == peers.end())
			return;
		Peer peer = std::move(it->second);
		peers.erase(it);
		peer.enet->data = nullptr;
		peer.lastProgress = getTime();
		peer.connectId = peer.enet->connectID;
		if (!updateClosing(peer))
			closing.push_back(std::move(peer));
	}

	void release(ConnectionId connection) override
	{
		auto it = peers.find(connection);
		if (it == peers.end())
			return;
		ENetPeer *peer = it->second.enet;
		peers.erase(it);
		peer->data = nullptr;
		// The other side still waits for acknowledgements, which ENet would discard.
		enet_host_flush(enet);
		enet_peer_disconnect_now(peer, 0);
	}

	void flush() override { enet_host_flush(enet); }

	std::string getAddress() const override { return host + ":" + std::to_string(enet->address.port); }

private:
	// Limits the time that one update can take.
	static constexpr int MAX_EVENTS = 10000;
	// ENet makes unreliable packets wait for the reliable ones that were sent
	// before them in the same channel, so they have their own.
	static constexpr int ENET_CHANNEL_COUNT = CHANNEL_COUNT * 2;

	static constexpr size_t MAX_QUEUE = 16 * 1024 * 1024;
	// How many times longer than the timeout one packet can take while others arrive.
	static constexpr int MAX_TIMEOUTS = 3;
	// The memory that the other side can use for packets that wait for a lost one.
	static constexpr size_t MIN_WAITING_DATA = 1024 * 1024;

	// The reliable packets from the oldest one that was not acknowledged. The other
	// side has to store all others until it arrives, so this limits their size.
	class Window
	{
	public:
		static constexpr size_t MAX_SIZE = MIN_WAITING_DATA / 2;

		bool isFull() const { return size >= MAX_SIZE; }

		// Returns the index of the packet.
		size_t add(ENetPacket *packet)
		{
			packets.push_back({packet, packet->dataLength + PACKET_OVERHEAD, false});
			size += packets.back().size;
			return first + packets.size() - 1;
		}

		void acknowledge(size_t index)
		{
			packets[index - first].acknowledged = true;
			for (; !packets.empty() && packets.front().acknowledged; first++)
			{
				size -= packets.front().size;
				packets.pop_front();
			}
		}

		bool isEmpty() const { return packets.empty(); }

		// Returns a value that changes when a part of the oldest packet is
		// acknowledged. ENet has a reference to the packet for each part.
		std::pair<size_t, size_t> getProgress() const
		{
			return {first, packets.empty() ? 0 : packets.front().packet->referenceCount};
		}

	private:
		// More than the memory that ENet uses for a packet besides its data.
		static constexpr size_t PACKET_OVERHEAD = 256;

		struct Packet
		{
			ENetPacket *packet;
			size_t size;
			bool acknowledged;
		};

		std::deque<Packet> packets;
		size_t first = 0;
		size_t size = 0;
	};

	// Lets a packet report that ENet does not need it anymore.
	struct WindowEntry
	{
		std::shared_ptr<Window> window;
		size_t index;
	};

	struct WaitingPacket
	{
		Message data;
		int channel;
		double time;
	};

	struct Peer
	{
		ENetPeer *enet;
		// Packets can outlive this.
		std::shared_ptr<Window> window = std::make_shared<Window>();
		std::deque<WaitingPacket> waiting;
		size_t waitingSize = 0;
		std::pair<size_t, size_t> progress;
		double lastProgress = 0;
		enet_uint32 receivedData = 0;
		// Identifies the connection after closing, because ENet uses its peers again.
		enet_uint32 connectId = 0;
	};

	static double getTime() { return love::timer::Timer::getTime(); }

	static void sendPacket(Peer &peer, ENetPacket *packet, int channel)
	{
		if (packet && enet_peer_send(peer.enet, (enet_uint8) channel, packet) < 0)
			enet_packet_destroy(packet);
	}

	static void sendWaiting(Peer &peer)
	{
		while (!peer.waiting.empty() && !peer.window->isFull())
		{
			WaitingPacket next = std::move(peer.waiting.front());
			peer.waiting.pop_front();
			peer.waitingSize -= next.data.size() + sizeof(WaitingPacket);
			ENetPacket *packet = enet_packet_create(next.data.data(), next.data.size(), ENET_PACKET_FLAG_RELIABLE);
			if (!packet)
				continue;
			packet->userData = new WindowEntry{peer.window, peer.window->add(packet)};
			packet->freeCallback = [](ENetPacket *p)
			{
				auto entry = static_cast<WindowEntry *>(p->userData);
				entry->window->acknowledge(entry->index);
				delete entry;
			};
			sendPacket(peer, packet, next.channel);
		}
	}

	static double getTimeWithoutProgress(Peer &peer)
	{
		auto progress = peer.window->getProgress();
		if (progress != peer.progress || (peer.window->isEmpty() && peer.connectId == 0))
			peer.lastProgress = getTime();
		peer.progress = progress;
		return getTime() - peer.lastProgress;
	}

	// Sends the rest of the packets and disconnects. Returns true when this is done.
	bool updateClosing(Peer &peer)
	{
		if (peer.enet->connectID != peer.connectId || peer.enet->state == ENET_PEER_STATE_DISCONNECTED)
			return true;
		bool isWaiting = !peer.waiting.empty();
		sendWaiting(peer);
		if (peer.waiting.empty() && (isWaiting || peer.enet->state == ENET_PEER_STATE_CONNECTED))
			enet_peer_disconnect_later(peer.enet, 0);
		if (getTimeWithoutProgress(peer) < settings.timeout)
			return false;
		enet_peer_reset(peer.enet);
		return true;
	}

	void removeClosing(ENetPeer *peer)
	{
		auto isPeer = [=](const Peer &p) { return p.enet == peer; };
		closing.erase(std::remove_if(closing.begin(), closing.end(), isPeer), closing.end());
	}

	ConnectionId add(ENetPeer *peer)
	{
		ConnectionId id = ++lastId;
		peer->data = reinterpret_cast<void *>(static_cast<uintptr_t>(id));
		peers[id].enet = peer;
		peers[id].lastProgress = getTime();
		auto timeout = (enet_uint32) (settings.timeout * 1000);
		enet_peer_timeout(peer, 0, timeout, timeout);
		return id;
	}

	static ConnectionId getId(const ENetPeer *peer)
	{
		return static_cast<ConnectionId>(reinterpret_cast<uintptr_t>(peer->data));
	}

	TransportSettings settings;
	std::string host;
	ENetHost *enet;
	std::map<ConnectionId, Peer> peers;
	// Connections that still send packets after they were closed.
	std::vector<Peer> closing;
	ConnectionId lastId = 0;
};

}

TransportFactory getUDPTransport()
{
	return {
		[](const std::string &address, const TransportSettings &settings) { return std::make_unique<UDPTransport>(parseAddress(address), settings, true); },
		[](const std::string &address, const TransportSettings &settings) { return std::make_unique<UDPTransport>(parseAddress(address), settings, false); },
	};
}

}
}

#else

namespace fervor
{
namespace network
{

TransportFactory getUDPTransport() { return {}; }

}
}

#endif
