#include "../internal.h"

#include "network.h"

#include "timer/Timer.h"

#include <algorithm>
#include <array>
#include <deque>
#include <map>
#include <mutex>
#include <random>

namespace fervor
{
namespace network
{

namespace
{

// The first byte of a packet has its type in the lower half and its channel in
// the upper one.
enum class PacketType : uint8_t
{
	// From the client: magic number, version, login.
	Hello,
	// From the server, when the client is accepted.
	Welcome,
	// Reason, message, the number of reliable messages in each channel. The sender
	// closes the connection.
	Goodbye,
	Reliable,
	// Sequence number, message.
	Unreliable,
	// The time of the sender, which is returned in a pong.
	Ping,
	Pong,
};

constexpr uint32_t MAGIC = 0x31565246;
constexpr double PING_INTERVAL = 1;
// More than the size of everything that is added to the message of a game.
constexpr size_t MAX_HEADER_SIZE = 256;
// Connections that are only accepted to tell the client that the server is full.
constexpr int EXTRA_CONNECTIONS = 16;
// Limits the messages that a server can send before it accepts the client.
constexpr size_t MAX_EARLY_SIZE = 1024 * 1024;

double getTime()
{
	return love::timer::Timer::getTime();
}

double getRandom()
{
	static thread_local std::minstd_rand random(std::random_device{}());
	return std::uniform_real_distribution<double>()(random);
}

// What happened during the update of a transport. The transport is not used from
// its own functions this way.
struct TransportEvent
{
	enum class Type { Connected, Disconnected, Received, Active } type;
	ConnectionId connection;
	std::string text;
	Message packet;
};

class EventCollector : public Transport::Handler
{
public:
	void connected(ConnectionId connection, const std::string &address) override
	{
		events.push_back({TransportEvent::Type::Connected, connection, address, {}});
	}

	void disconnected(ConnectionId connection, const std::string &message) override
	{
		events.push_back({TransportEvent::Type::Disconnected, connection, message, {}});
	}

	void received(ConnectionId connection, const void *data, size_t size) override
	{
		auto bytes = static_cast<const uint8_t *>(data);
		events.push_back({TransportEvent::Type::Received, connection, "", Message(bytes, bytes + size)});
	}

	void active(ConnectionId connection) override
	{
		events.push_back({TransportEvent::Type::Active, connection, "", {}});
	}

	std::vector<TransportEvent> events;
};

struct Goodbye
{
	DisconnectReason reason;
	std::string message;
	std::array<size_t, CHANNEL_COUNT> reliableMessages;
};

// One side of a connection.
class Link
{
public:
	Link(Transport &transport, ConnectionId id, const Settings &settings)
		: transport(transport)
		, id(id)
		, settings(settings)
		, lastReceived(getTime())
	{
	}

	void setConditions(const Conditions &conditions) { settings.conditions = conditions; }
	const Stats &getStats() const { return stats; }
	ConnectionId getId() const { return id; }
	bool isLost() const { return getTime() - lastReceived > settings.timeout; }

	void setGoodbye(const Goodbye &goodbye)
	{
		this->goodbye = goodbye;
	}
	const std::optional<Goodbye> &getGoodbye() const { return goodbye; }
	// Returns whether the other side said goodbye and all of its messages arrived.
	// Messages in other channels can arrive after the goodbye.
	bool isFinished() const
	{
		return goodbye && (goodbye->reliableMessages == receivedMessages || isLost());
	}

	void send(const Message &message, Delivery delivery, int channel)
	{
		if (message.size() > settings.maxMessageSize)
			throw love::Exception("The message has %zu bytes, but the maximum is %zu.", message.size(), settings.maxMessageSize);
		if (channel < 0 || channel >= CHANNEL_COUNT)
			throw love::Exception("Invalid channel: %d", channel);

		Writer header;
		if (delivery == Delivery::Reliable)
		{
			header.write(getHeader(PacketType::Reliable, channel));
			sentMessages[channel]++;
		}
		else
		{
			header.write(getHeader(PacketType::Unreliable, channel));
			header.write(++sentSequences[channel]);
		}
		Message packet = header.getMessage();
		packet.insert(packet.end(), message.begin(), message.end());
		sendPacket(std::move(packet), delivery, channel);
	}

	void sendHello(const Message &login)
	{
		Writer writer;
		writer.write(getHeader(PacketType::Hello));
		writer.write(MAGIC);
		writer.write(settings.version);
		writer.write(login);
		sendPacket(writer, Delivery::Reliable, 0);
	}

	void sendWelcome() { sendPacket({getHeader(PacketType::Welcome)}, Delivery::Reliable, 0); }

	// Sends everything that is waiting and closes the connection.
	void close(DisconnectReason reason, const std::string &message)
	{
		for (Delayed &d : delayed)
			transmit(d.packet, d.delivery, d.channel);
		delayed.clear();

		Writer writer;
		writer.write(getHeader(PacketType::Goodbye));
		writer.write(reason);
		writer.write(message.substr(0, settings.maxMessageSize));
		for (size_t count : sentMessages)
			writer.writeSize(count);
		transmit(writer, Delivery::Reliable, 0);
		transport.close(id);
	}

	void update()
	{
		double time = getTime();
		if (time >= nextPing)
		{
			nextPing = time + PING_INTERVAL;
			Writer writer;
			writer.write(getHeader(PacketType::Ping));
			writer.write(time);
			sendPacket(writer, Delivery::Unreliable, 0);
		}

		auto due = std::stable_partition(delayed.begin(), delayed.end(), [&](const Delayed &d) { return d.time <= time; });
		std::stable_sort(delayed.begin(), due, [](const Delayed &a, const Delayed &b) { return a.time < b.time; });
		for (auto it = delayed.begin(); it != due; ++it)
			transmit(it->packet, it->delivery, it->channel);
		delayed.erase(delayed.begin(), due);
	}

	void setActive() { lastReceived = getTime(); }

	void countReceived(size_t size)
	{
		setActive();
		stats.bytesReceived += size;
	}

	// Handles packets that are the same for both sides. Returns false if the
	// packet is invalid.
	bool receive(PacketType type, int channel, const Message &packet, std::optional<Received> &received)
	{
		Reader reader(packet);
		reader.read<uint8_t>();
		switch (type)
		{
		case PacketType::Unreliable:
		{
			uint16_t sequence = reader.read<uint16_t>();
			if (!reader.isValid())
				return false;
			// Sequence numbers wrap around.
			if (static_cast<int16_t>(sequence - receivedSequences[channel]) <= 0)
				return true;
			receivedSequences[channel] = sequence;
			break;
		}
		case PacketType::Reliable:
			receivedMessages[channel]++;
			break;
		case PacketType::Ping:
		{
			double time = reader.read<double>();
			if (!reader.isComplete())
				return false;
			Writer writer;
			writer.write(getHeader(PacketType::Pong));
			writer.write(time);
			sendPacket(writer, Delivery::Unreliable, 0);
			return true;
		}
		case PacketType::Pong:
		{
			double ping = getTime() - reader.read<double>();
			if (!reader.isComplete() || !(ping >= 0 && ping < 3600))
				return false;
			stats.ping = stats.ping == 0 ? ping : stats.ping + (ping - stats.ping) * 0.2;
			return true;
		}
		default:
			return false;
		}

		if (reader.getRemaining() > settings.maxMessageSize)
			return false;
		received = Received{SERVER, channel, Message(packet.end() - (ptrdiff_t) reader.getRemaining(), packet.end())};
		return true;
	}

private:
	struct Delayed
	{
		double time;
		Message packet;
		Delivery delivery;
		int channel;
	};

	static uint8_t getHeader(PacketType type, int channel = 0)
	{
		return static_cast<uint8_t>(static_cast<int>(type) | channel << 4);
	}

	void sendPacket(Message packet, Delivery delivery, int channel)
	{
		const Conditions &c = settings.conditions;
		if (c.latency <= 0 && c.jitter <= 0 && c.loss <= 0 && delayed.empty())
		{
			transmit(packet, delivery, channel);
			return;
		}

		double time = getTime() + c.latency + c.jitter * getRandom();
		bool lost = getRandom() < c.loss;
		if (delivery == Delivery::Unreliable && lost)
			return;
		if (delivery == Delivery::Reliable)
		{
			// A lost message is sent again, and the ones after it have to wait.
			if (lost)
				time += 0.1 + c.latency * 2;
			time = lastReliable[channel] = std::max(time, lastReliable[channel]);
		}
		delayed.push_back({time, std::move(packet), delivery, channel});
	}

	void transmit(const Message &packet, Delivery delivery, int channel)
	{
		stats.bytesSent += packet.size();
		transport.send(id, packet.data(), packet.size(), delivery, channel);
	}

	Transport &transport;
	ConnectionId id;
	Settings settings;
	Stats stats;

	double lastReceived;
	double nextPing = 0;
	std::optional<Goodbye> goodbye;
	std::array<size_t, CHANNEL_COUNT> sentMessages = {};
	std::array<size_t, CHANNEL_COUNT> receivedMessages = {};
	std::array<uint16_t, CHANNEL_COUNT> sentSequences = {};
	std::array<uint16_t, CHANNEL_COUNT> receivedSequences = {};
	std::array<double, CHANNEL_COUNT> lastReliable = {};
	std::deque<Delayed> delayed;
};

std::optional<std::pair<PacketType, int>> parseHeader(const Message &packet)
{
	if (packet.empty())
		return {};
	int type = packet[0] & 0xF, channel = packet[0] >> 4;
	if (type > (int) PacketType::Pong || channel >= CHANNEL_COUNT)
		return {};
	return std::make_pair((PacketType) type, channel);
}

std::optional<Goodbye> parseGoodbye(const Message &packet)
{
	Reader reader(packet);
	reader.read<uint8_t>();
	Goodbye goodbye;
	goodbye.reason = reader.read<DisconnectReason>();
	goodbye.message = reader.read<std::string>();
	for (size_t &count : goodbye.reliableMessages)
		count = reader.readSize();
	if (!reader.isComplete() || goodbye.reason < DisconnectReason::Closed || goodbye.reason > DisconnectReason::InvalidData)
		return {};
	return goodbye;
}

TransportSettings getTransportSettings(const Settings &settings, int maxConnections)
{
	return {settings.maxMessageSize + settings.version.size() + MAX_HEADER_SIZE, maxConnections, settings.timeout};
}

// Returns events until the current ones are all returned.
class EventQueue
{
public:
	template <typename Update>
	std::optional<Event> poll(Update update)
	{
		if (events.empty())
		{
			if (std::exchange(updated, false))
				return {};
			update();
			updated = !events.empty();
			if (!updated)
				return {};
		}
		Event event = std::move(events.front());
		events.pop_front();
		return event;
	}

	void push(Event event) { events.push_back(std::move(event)); }

	void remove(PeerId peer)
	{
		auto isFromPeer = [=](const Event &event) { return std::visit([](const auto &e) { return e.peer; }, event) == peer; };
		events.erase(std::remove_if(events.begin(), events.end(), isFromPeer), events.end());
	}

private:
	std::deque<Event> events;
	bool updated = false;
};

struct Registry
{
	std::mutex mutex;
	std::map<std::string, TransportFactory> factories;
};

Registry &getRegistry()
{
	static Registry registry{{}, {
		{"memory", getMemoryTransport()},
		{"udp", getUDPTransport()},
		{"ws", getWebSocketTransport()},
		{"wss", getSecureWebSocketTransport()},
		{"steam", getSteamTransport()},
	}};
	return registry;
}

TransportFactory findFactory(const std::string &scheme)
{
	Registry &registry = getRegistry();
	std::lock_guard<std::mutex> lock(registry.mutex);
	auto it = registry.factories.find(scheme);
	return it != registry.factories.end() ? it->second : TransportFactory();
}

std::unique_ptr<Transport> openTransport(const std::string &address, bool listen, const TransportSettings &settings, std::string &scheme)
{
	size_t separator = address.find("://");
	if (separator == std::string::npos)
		throw love::Exception("The address '%s' has to begin with the kind of connection, like udp://", address.c_str());
	scheme = address.substr(0, separator);
	TransportFactory factory = findFactory(scheme);
	const auto &open = listen ? factory.listen : factory.connect;
	if (!open)
		throw love::Exception("%s at %s:// addresses is not supported on this system.", listen ? "Listening" : "Connecting", scheme.c_str());
	std::unique_ptr<Transport> transport = open(address.substr(separator + 3), settings);
	if (!transport)
		throw love::Exception("Could not use the address '%s'.", address.c_str());
	return transport;
}

class ServerObject : public love::Object
{
public:
	static love::Type type;

	ServerObject(const ServerSettings &settings)
		: settings(settings)
	{
		if (settings.maxPeers < 1)
			throw love::Exception("A server needs at least one peer.");
	}

	~ServerObject()
	{
		try
		{
			close("");
		}
		catch (const std::exception &)
		{
		}
	}

	void listen(const std::string &address)
	{
		Listener listener;
		listener.transport = openTransport(address, true, getTransportSettings(settings, settings.maxPeers + EXTRA_CONNECTIONS), listener.scheme);
		listeners.push_back(std::move(listener));
	}

	std::vector<std::string> getListenAddresses() const
	{
		std::vector<std::string> addresses;
		for (const Listener &listener : listeners)
			addresses.push_back(listener.scheme + "://" + listener.transport->getAddress());
		return addresses;
	}

	std::optional<Event> poll()
	{
		return events.poll([this]() { update(); });
	}

	bool send(PeerId peer, const Message &message, Delivery delivery, int channel)
	{
		Connection *connection = find(peer);
		if (!connection)
			return false;
		connection->link.send(message, delivery, channel);
		return true;
	}

	void broadcast(const Message &message, Delivery delivery, int channel, std::optional<PeerId> except)
	{
		for (auto &peer : peers)
		{
			if (peer.first != except)
				peer.second->link.send(message, delivery, channel);
		}
	}

	void disconnect(PeerId peer, const std::string &message)
	{
		if (Connection *connection = find(peer))
			remove(*connection, DisconnectReason::Closed, message, false);
	}

	void close(const std::string &message)
	{
		while (!connections.empty())
			remove(*connections.begin()->second, DisconnectReason::Closed, message, false);
		for (Listener &listener : listeners)
			listener.transport->flush();
		listeners.clear();
	}

	std::vector<PeerId> getPeers() const
	{
		std::vector<PeerId> ids;
		for (const auto &peer : peers)
			ids.push_back(peer.first);
		return ids;
	}

	bool isConnected(PeerId peer) const { return peers.count(peer) > 0; }
	std::string getAddress(PeerId peer) const { return get(peer).address; }
	Stats getStats(PeerId peer) const { return get(peer).link.getStats(); }

	void setConditions(const Conditions &conditions)
	{
		settings.conditions = conditions;
		for (auto &connection : connections)
			connection.second->link.setConditions(conditions);
	}

private:
	struct Listener
	{
		std::string scheme;
		std::unique_ptr<Transport> transport;
	};

	using Key = std::pair<Transport *, ConnectionId>;

	struct Connection
	{
		Key key;
		std::string address;
		Link link;
		double started = getTime();
		// This is 0 until the client is accepted.
		PeerId peer = 0;
	};

	Connection *find(PeerId peer) const
	{
		auto it = peers.find(peer);
		return it != peers.end() ? it->second : nullptr;
	}

	const Connection &get(PeerId peer) const
	{
		const Connection *connection = find(peer);
		if (!connection)
			throw love::Exception("The peer %u is not connected.", peer);
		return *connection;
	}

	void update()
	{
		for (Listener &listener : listeners)
		{
			EventCollector collector;
			listener.transport->update(collector);
			for (const TransportEvent &event : collector.events)
				handle(listener, event);
		}

		std::vector<Connection *> lost, finished;
		for (auto &connection : connections)
		{
			// Clients have to log in soon, even if they send other packets.
			Connection &c = *connection.second;
			if (c.link.getGoodbye())
			{
				if (c.link.isFinished())
					finished.push_back(&c);
				continue;
			}
			c.link.update();
			if (c.link.isLost() || (!c.peer && getTime() - c.started > settings.timeout))
				lost.push_back(&c);
		}
		for (Connection *connection : lost)
			remove(*connection, DisconnectReason::Lost, "The connection timed out.", true);
		for (Connection *connection : finished)
		{
			connection->key.first->release(connection->key.second);
			forget(*connection, connection->link.getGoodbye()->reason, connection->link.getGoodbye()->message);
		}
		for (Listener &listener : listeners)
			listener.transport->flush();
	}

	void handle(const Listener &listener, const TransportEvent &event)
	{
		Key key(listener.transport.get(), event.connection);
		if (event.type == TransportEvent::Type::Connected)
		{
			std::string address = listener.scheme + "://" + event.text;
			connections.emplace(key, new Connection{key, address, Link(*key.first, key.second, settings)});
			return;
		}

		auto it = connections.find(key);
		if (it == connections.end())
			return;
		Connection &connection = *it->second;
		const std::optional<Goodbye> &goodbye = connection.link.getGoodbye();
		if (event.type == TransportEvent::Type::Disconnected)
			forget(connection, goodbye ? goodbye->reason : DisconnectReason::Lost, goodbye ? goodbye->message : event.text);
		else if (event.type == TransportEvent::Type::Active)
			connection.link.setActive();
		else
			receive(connection, event.packet);
	}

	void receive(Connection &connection, const Message &packet)
	{
		auto header = parseHeader(packet);
		if (!header)
			return removeInvalid(connection);

		connection.link.countReceived(packet.size());
		if (!connection.peer)
		{
			if (header->first == PacketType::Hello)
				accept(connection, packet);
			// Unreliable packets can arrive before the first reliable one.
			else if (header->first != PacketType::Ping && header->first != PacketType::Pong)
				removeInvalid(connection);
			return;
		}

		if (header->first == PacketType::Goodbye)
		{
			std::optional<Goodbye> goodbye = parseGoodbye(packet);
			if (!goodbye || connection.link.getGoodbye())
				return removeInvalid(connection);
			connection.link.setGoodbye(*goodbye);
			return;
		}

		std::optional<Received> received;
		if (!connection.link.receive(header->first, header->second, packet, received))
			return removeInvalid(connection);
		if (received)
		{
			received->peer = connection.peer;
			events.push(std::move(*received));
		}
	}

	void accept(Connection &connection, const Message &packet)
	{
		Reader reader(packet);
		reader.read<uint8_t>();
		uint32_t magic = reader.read<uint32_t>();
		std::string version = reader.read<std::string>();
		Message login = reader.read<Message>();
		if (magic != MAGIC || !reader.isComplete())
			return removeInvalid(connection);
		if (version != settings.version)
			return remove(connection, DisconnectReason::VersionMismatch, "The server has version '" + settings.version + "'.", false);
		if ((int) peers.size() >= settings.maxPeers)
			return remove(connection, DisconnectReason::ServerFull, "The server is full.", false);

		connection.peer = ++lastPeer;
		peers[connection.peer] = &connection;
		connection.link.sendWelcome();
		events.push(Connected{connection.peer, std::move(login)});
	}

	void removeInvalid(Connection &connection)
	{
		remove(connection, DisconnectReason::InvalidData, "Invalid data was received.", true);
	}

	// Tells the other side about the reason and closes the connection.
	void remove(Connection &connection, DisconnectReason reason, const std::string &message, bool notify)
	{
		connection.link.close(reason, message);
		if (!notify && connection.peer)
		{
			events.remove(connection.peer);
			peers.erase(connection.peer);
			connection.peer = 0;
		}
		forget(connection, reason, message);
	}

	void forget(Connection &connection, DisconnectReason reason, std::string message)
	{
		if (connection.peer)
		{
			peers.erase(connection.peer);
			events.push(Disconnected{connection.peer, reason, message});
		}
		Key key = connection.key;
		connections.erase(key);
	}

	ServerSettings settings;
	std::vector<Listener> listeners;
	std::map<Key, std::unique_ptr<Connection>> connections;
	std::map<PeerId, Connection *> peers;
	PeerId lastPeer = 0;
	EventQueue events;
};

love::Type ServerObject::type("Server", &love::Object::type);

class ClientObject : public love::Object
{
public:
	static love::Type type;

	ClientObject(const std::string &address, const ClientSettings &settings)
		: settings(settings)
		, started(getTime())
	{
		if (settings.login.size() > settings.maxMessageSize)
			throw love::Exception("The login data is larger than the maximum message size.");
		std::string scheme;
		transport = openTransport(address, false, getTransportSettings(settings, 1), scheme);
	}

	~ClientObject()
	{
		try
		{
			disconnect("");
		}
		catch (const std::exception &)
		{
		}
	}

	ClientState getState() const { return state; }

	std::optional<Event> poll()
	{
		return events.poll([this]() { update(); });
	}

	bool send(const Message &message, Delivery delivery, int channel)
	{
		if (state != ClientState::Connected)
			return false;
		link->send(message, delivery, channel);
		return true;
	}

	void disconnect(const std::string &message)
	{
		if (state == ClientState::Disconnected)
			return;
		close(DisconnectReason::Closed, message);
		// There is nothing to finish if there was no connection yet.
		if (isAbandoned)
			transport.reset();
		events.remove(SERVER);
	}

	Stats getStats() const { return link ? link->getStats() : Stats(); }

	void setConditions(const Conditions &conditions)
	{
		settings.conditions = conditions;
		if (link)
			link->setConditions(conditions);
	}

private:
	void update()
	{
		// The transport is also updated after disconnecting, to finish sending.
		if (!transport)
			return;
		EventCollector collector;
		transport->update(collector);
		for (const TransportEvent &event : collector.events)
		{
			if (state != ClientState::Disconnected)
				handle(event);
		}

		if (state != ClientState::Disconnected && link && link->getGoodbye())
		{
			if (link->isFinished())
			{
				Goodbye goodbye = *link->getGoodbye();
				transport->release(link->getId());
				link.reset();
				state = ClientState::Disconnected;
				events.push(Disconnected{SERVER, goodbye.reason, goodbye.message});
			}
			transport->flush();
			return;
		}
		if (state != ClientState::Disconnected && link)
			link->update();
		if (state == ClientState::Connected && link->isLost())
			fail(DisconnectReason::Lost, "The connection timed out.");
		else if (state == ClientState::Connecting && getTime() - started > settings.timeout)
			fail(DisconnectReason::Unreachable, "The server did not answer.");
		transport->flush();
		if (isAbandoned)
			transport.reset();
	}

	void handle(const TransportEvent &event)
	{
		switch (event.type)
		{
		case TransportEvent::Type::Connected:
			link.emplace(*transport, event.connection, settings);
			link->sendHello(settings.login);
			break;
		case TransportEvent::Type::Disconnected:
		{
			std::optional<Goodbye> goodbye = link ? link->getGoodbye() : std::nullopt;
			link.reset();
			if (goodbye)
				fail(goodbye->reason, goodbye->message);
			else
				fail(state == ClientState::Connected ? DisconnectReason::Lost : DisconnectReason::Unreachable, event.text);
			break;
		}
		case TransportEvent::Type::Received:
			if (link)
				receive(event.packet);
			break;
		case TransportEvent::Type::Active:
			if (link)
				link->setActive();
			break;
		}
	}

	void receive(const Message &packet)
	{
		auto header = parseHeader(packet);
		if (!header)
			return failInvalid();

		link->countReceived(packet.size());
		if (header->first == PacketType::Goodbye)
		{
			std::optional<Goodbye> goodbye = parseGoodbye(packet);
			if (!goodbye || link->getGoodbye())
				return failInvalid();
			return link->setGoodbye(*goodbye);
		}
		if (header->first == PacketType::Welcome)
		{
			if (state != ClientState::Connecting || packet.size() != 1)
				return failInvalid();
			state = ClientState::Connected;
			events.push(Connected{});
			// Messages in other channels can arrive before the welcome.
			for (Received &received : early)
				events.push(std::move(received));
			early.clear();
			return;
		}

		std::optional<Received> received;
		if (!link->receive(header->first, header->second, packet, received))
			return failInvalid();
		if (!received)
			return;
		if (state == ClientState::Connected)
		{
			events.push(std::move(*received));
			return;
		}
		earlySize += sizeof(Received) + received->message.size();
		if (earlySize > settings.maxMessageSize * 4 + MAX_EARLY_SIZE)
			return failInvalid();
		early.push_back(std::move(*received));
	}

	void failInvalid()
	{
		fail(DisconnectReason::InvalidData, "Invalid data was received.");
	}

	void fail(DisconnectReason reason, std::string message)
	{
		close(reason, message);
		events.push(Disconnected{SERVER, reason, message});
	}

	void close(DisconnectReason reason, const std::string &message)
	{
		state = ClientState::Disconnected;
		if (link)
		{
			link->close(reason, message);
			transport->flush();
		}
		else
			isAbandoned = true;
	}

	ClientSettings settings;
	double started;
	ClientState state = ClientState::Connecting;
	std::unique_ptr<Transport> transport;
	std::optional<Link> link;
	std::vector<Received> early;
	size_t earlySize = 0;
	bool isAbandoned = false;
	EventQueue events;
};

love::Type ClientObject::type("Client", &love::Object::type);

ServerObject *server(const Server &handle) { return get<ServerObject>(handle); }
ClientObject *client(const Client &handle) { return get<ClientObject>(handle); }

template <typename E, size_t N>
bool findName(const char *const (&names)[N], const std::string &name, E &value)
{
	for (size_t i = 0; i < N; i++)
	{
		if (name == names[i])
		{
			value = (E) i;
			return true;
		}
	}
	return false;
}

const char *const DELIVERY_NAMES[] = {"reliable", "unreliable"};
const char *const REASON_NAMES[] = {"closed", "unreachable", "lost", "serverfull", "versionmismatch", "invaliddata"};
const char *const STATE_NAMES[] = {"connecting", "connected", "disconnected"};

}

const char *toString(Delivery value) { return DELIVERY_NAMES[(int) value]; }
const char *toString(DisconnectReason value) { return REASON_NAMES[(int) value]; }
const char *toString(ClientState value) { return STATE_NAMES[(int) value]; }
bool fromString(const std::string &name, Delivery &value) { return findName(DELIVERY_NAMES, name, value); }
bool fromString(const std::string &name, DisconnectReason &value) { return findName(REASON_NAMES, name, value); }
bool fromString(const std::string &name, ClientState &value) { return findName(STATE_NAMES, name, value); }

void Server::listen(const std::string &address) { server(*this)->listen(address); }
std::vector<std::string> Server::getListenAddresses() const { return server(*this)->getListenAddresses(); }
std::optional<Event> Server::poll() { return server(*this)->poll(); }
bool Server::send(PeerId peer, const Message &message, Delivery delivery, int channel) { return server(*this)->send(peer, message, delivery, channel); }
void Server::broadcast(const Message &message, Delivery delivery, int channel, std::optional<PeerId> except) { server(*this)->broadcast(message, delivery, channel, except); }
void Server::disconnect(PeerId peer, const std::string &message) { server(*this)->disconnect(peer, message); }
void Server::close(const std::string &message) { server(*this)->close(message); }
std::vector<PeerId> Server::getPeers() const { return server(*this)->getPeers(); }
bool Server::isConnected(PeerId peer) const { return server(*this)->isConnected(peer); }
std::string Server::getAddress(PeerId peer) const { return server(*this)->getAddress(peer); }
Stats Server::getStats(PeerId peer) const { return server(*this)->getStats(peer); }
void Server::setConditions(const Conditions &conditions) { server(*this)->setConditions(conditions); }

ClientState Client::getState() const { return client(*this)->getState(); }
std::optional<Event> Client::poll() { return client(*this)->poll(); }
bool Client::send(const Message &message, Delivery delivery, int channel) { return client(*this)->send(message, delivery, channel); }
void Client::disconnect(const std::string &message) { client(*this)->disconnect(message); }
Stats Client::getStats() const { return client(*this)->getStats(); }
void Client::setConditions(const Conditions &conditions) { client(*this)->setConditions(conditions); }

Server newServer(const ServerSettings &settings) { return adopt<Server>(new ServerObject(settings)); }
Client connect(const std::string &address, const ClientSettings &settings) { return adopt<Client>(new ClientObject(address, settings)); }
bool canConnect(const std::string &scheme) { return (bool) findFactory(scheme).connect; }
bool canListen(const std::string &scheme) { return (bool) findFactory(scheme).listen; }

Transport::~Transport()
{
}

Transport::Handler::~Handler()
{
}

void registerTransport(const std::string &scheme, const TransportFactory &factory)
{
	Registry &registry = getRegistry();
	std::lock_guard<std::mutex> lock(registry.mutex);
	registry.factories[scheme] = factory;
}

HostAddress parseAddress(const std::string &address, std::optional<uint16_t> defaultPort)
{
	HostAddress result;
	size_t slash = address.find('/');
	if (slash != std::string::npos)
		result.path = address.substr(slash);
	std::string authority = address.substr(0, slash);

	size_t colon = authority.rfind(':');
	result.host = authority.substr(0, colon);
	if (colon == std::string::npos && defaultPort)
		result.port = *defaultPort;
	else
	{
		std::string port = colon == std::string::npos ? "" : authority.substr(colon + 1);
		bool valid = !port.empty() && port.size() <= 5 && port.find_first_not_of("0123456789") == std::string::npos;
		if (!valid || std::stoi(port) > 65535)
			throw love::Exception("The address '%s' needs a valid port.", address.c_str());
		result.port = (uint16_t) std::stoi(port);
	}
	if (result.host.empty())
		throw love::Exception("The address '%s' needs a host.", address.c_str());
	return result;
}

}
}
