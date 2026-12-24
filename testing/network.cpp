#include "test.h"

#include <fervor/transport.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <memory>

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace network;

// Runs a function with every kind of address that works on this system.
static void forEachAddress(const std::function<void(const std::string &)> &function)
{
	for (const char *address : {"memory://test", "udp://*:0", "ws://*:0"})
	{
		std::string scheme = std::string(address).substr(0, std::string(address).find(':'));
		if (canListen(scheme))
			function(address);
	}
}

static std::string getClientAddress(const Server &server, size_t index = 0)
{
	std::string address = server.getListenAddresses().at(index);
	size_t star = address.find('*');
	return star == std::string::npos ? address : address.replace(star, 1, "127.0.0.1");
}

// Collects the events of a server and clients.
struct Session
{
	Server server;
	std::vector<Client> clients;
	std::vector<Event> serverEvents;
	std::vector<std::vector<Event>> clientEvents;

	Session(const std::string &address, const ServerSettings &settings = {})
		: server(newServer(settings))
	{
		server.listen(address);
	}

	size_t connect(const ClientSettings &settings = {}) { return connect(getClientAddress(server), settings); }

	size_t connect(const std::string &address, const ClientSettings &settings = {})
	{
		clients.push_back(network::connect(address, settings));
		clientEvents.emplace_back();
		return clients.size() - 1;
	}

	void update()
	{
		while (auto e = server.poll())
			serverEvents.push_back(*e);
		for (size_t i = 0; i < clients.size(); i++)
		{
			while (auto e = clients[i].poll())
				clientEvents[i].push_back(*e);
		}
	}

	// Returns whether the condition became true.
	bool wait(const std::function<bool()> &condition, double timeout = 5)
	{
		double end = timer::getTime() + timeout;
		while (!condition())
		{
			if (timer::getTime() > end)
				return false;
			update();
			timer::sleep(0.001);
		}
		return true;
	}

	bool waitConnected(size_t client)
	{
		return wait([=]() { return clients[client].getState() == ClientState::Connected; });
	}
};

template <typename T>
static std::vector<T> filter(const std::vector<Event> &events)
{
	std::vector<T> result;
	for (const Event &event : events)
	{
		if (auto e = std::get_if<T>(&event))
			result.push_back(*e);
	}
	return result;
}

static Message toMessage(int value)
{
	Writer writer;
	writer.write(value);
	return writer;
}

static int toInt(const Message &message)
{
	return Reader(message).read<int>();
}

enum class Kind : uint8_t
{
	First, Second,
};

TEST(network, serialization)
{
	Writer writer;
	writer.write(-5);
	writer.write<uint16_t>(0x1234);
	writer.write(true);
	writer.write(Kind::Second);
	writer.write(1.5f);
	writer.write(-2.25);
	writer.write(Vec2{1, 2});
	writer.write("text");
	writer.write(Message{1, 2, 3});
	writer.writeSize(300);
	writer.write<int64_t>(-1234567890123);
	CHECK_EQ(writer.getMessage()[0], 0xFB);
	CHECK_EQ(writer.getMessage()[4], 0x34);

	const Message &message = writer;
	Reader reader(message);
	CHECK_EQ(reader.read<int>(), -5);
	CHECK_EQ(reader.read<uint16_t>(), 0x1234);
	CHECK(reader.read<bool>());
	CHECK_EQ(reader.read<Kind>(), Kind::Second);
	CHECK_EQ(reader.read<float>(), 1.5f);
	CHECK_EQ(reader.read<double>(), -2.25);
	CHECK_EQ(reader.read<Vec2>(), (Vec2{1, 2}));
	CHECK_EQ(reader.read<std::string>(), "text");
	CHECK(reader.read<Message>() == (Message{1, 2, 3}));
	CHECK_EQ(reader.readSize(), 300u);
	CHECK(!reader.isComplete());
	CHECK_EQ(reader.read<int64_t>(), -1234567890123);
	CHECK(reader.isComplete());
	CHECK_EQ(reader.read<int>(), 0);
	CHECK(!reader.isValid());

	// Sizes that are larger than the message.
	const Message invalid = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
	Reader invalidReader(invalid);
	CHECK_EQ(invalidReader.read<std::string>(), "");
	CHECK(!invalidReader.isValid());
	const Message tooLong = {200, 1, 'a'};
	Reader longReader(tooLong);
	CHECK(longReader.read<Message>().empty());
	CHECK(!longReader.isValid());
}

TEST(network, messages)
{
	forEachAddress([](const std::string &address)
	{
		Session s(address);
		ClientSettings settings;
		settings.login = {7, 8};
		s.connect(settings);
		s.connect();
		CHECK(!s.clients[0].send({1}));
		CHECK(s.waitConnected(0) && s.waitConnected(1));
		CHECK(std::holds_alternative<Connected>(s.clientEvents[0].at(0)));
		CHECK_EQ(s.server.getPeers().size(), 2u);

		auto connected = filter<Connected>(s.serverEvents);
		CHECK_EQ(connected.size(), 2u);
		PeerId first = connected.at(0).login.empty() ? connected.at(1).peer : connected.at(0).peer;
		CHECK_EQ(connected.at(0).login.size() + connected.at(1).login.size(), 2u);
		CHECK_EQ(s.server.getAddress(first).substr(0, 3), address.substr(0, 3));

		// Reliable messages arrive in order, including large and empty ones.
		for (int i = 0; i < 500; i++)
			CHECK(s.clients[0].send(toMessage(i), Delivery::Reliable, 3));
		Message large(60000);
		for (size_t i = 0; i < large.size(); i++)
			large[i] = (uint8_t) (i * 7);
		s.clients[0].send(large, Delivery::Reliable, 3);
		s.clients[0].send({}, Delivery::Reliable, 3);
		CHECK(s.wait([&]() { return filter<Received>(s.serverEvents).size() >= 502; }));
		auto received = filter<Received>(s.serverEvents);
		bool ordered = true;
		for (int i = 0; i < 500; i++)
			ordered = ordered && toInt(received.at(i).message) == i && received[i].channel == 3 && received[i].peer == first;
		CHECK(ordered);
		CHECK(received.at(500).message == large);
		CHECK(received.at(501).message.empty());

		// More than the buffers of the system can store at once.
		s.serverEvents.clear();
		for (int i = 0; i < 100; i++)
			CHECK(s.clients[0].send(Message(60000, (uint8_t) i)));
		CHECK(s.wait([&]() { return filter<Received>(s.serverEvents).size() >= 100; }, 20));
		received = filter<Received>(s.serverEvents);
		for (size_t i = 0; i < received.size(); i++)
			ordered = ordered && received[i].message == Message(60000, (uint8_t) i);
		CHECK(ordered);

		s.server.broadcast(toMessage(1), Delivery::Reliable, 0, first);
		s.server.send(first, toMessage(2));
		CHECK(s.wait([&]() { return filter<Received>(s.clientEvents[0]).size() >= 1 && !filter<Received>(s.clientEvents[1]).empty(); }));
		CHECK_EQ(toInt(filter<Received>(s.clientEvents[1])[0].message), 1);
		CHECK_THROWS(s.server.send(first, Message(70000)));
		CHECK_THROWS(s.server.send(first, {}, Delivery::Reliable, CHANNEL_COUNT));
		CHECK(!s.server.send(1000, {}));
		CHECK_THROWS(s.server.getAddress(1000));

		CHECK(s.wait([&]() { return s.clients[0].getStats().ping > 0 && s.server.getStats(first).ping > 0; }));
		CHECK(s.clients[0].getStats().ping < 1);
		CHECK(s.server.getStats(first).bytesReceived > 60000);
	});
}

TEST(network, disconnecting)
{
	forEachAddress([](const std::string &address)
	{
		// The other side gets everything that was sent before disconnecting.
		Session s(address);
		s.connect();
		s.connect();
		CHECK(s.waitConnected(0) && s.waitConnected(1));
		s.clients[0].send({1, 2, 3});
		s.clients[0].disconnect("bye");
		CHECK_EQ(s.clients[0].getState(), ClientState::Disconnected);
		CHECK(!s.clients[0].send({1}));
		CHECK(s.wait([&]() { return !filter<Disconnected>(s.serverEvents).empty(); }));
		CHECK_EQ(filter<Received>(s.serverEvents).size(), 1u);
		auto disconnected = filter<Disconnected>(s.serverEvents).at(0);
		CHECK_EQ(disconnected.reason, DisconnectReason::Closed);
		CHECK_EQ(disconnected.message, "bye");
		CHECK(filter<Disconnected>(s.clientEvents[0]).empty());

		PeerId peer = s.server.getPeers().at(0);
		s.serverEvents.clear();
		s.server.send(peer, {4});
		s.server.disconnect(peer, "kicked");
		CHECK(!s.server.isConnected(peer));
		CHECK(s.wait([&]() { return !filter<Disconnected>(s.clientEvents[1]).empty(); }));
		CHECK_EQ(filter<Received>(s.clientEvents[1]).size(), 1u);
		CHECK_EQ(filter<Disconnected>(s.clientEvents[1]).at(0).message, "kicked");
		CHECK(s.serverEvents.empty());

		// Releasing a handle disconnects as well.
		size_t third = s.connect();
		CHECK(s.waitConnected(third));
		s.clients.pop_back();
		CHECK(s.wait([&]() { return !filter<Disconnected>(s.serverEvents).empty(); }));

		size_t fourth = s.clients.size();
		s.clientEvents.resize(fourth);
		CHECK_EQ(s.connect(), fourth);
		CHECK(s.waitConnected(fourth));
		Client client = s.clients[fourth];
		s.server.close("closing");
		s.server.release();
		bool closed = false;
		for (int i = 0; i < 2000 && !closed; i++)
		{
			while (auto e = client.poll())
				closed = closed || (std::holds_alternative<Disconnected>(*e) && std::get<Disconnected>(*e).message == "closing");
			timer::sleep(0.001);
		}
		CHECK(closed);
	});
}

TEST(network, closingWhileReceiving)
{
	forEachAddress([](const std::string &address)
	{
		// The last messages arrive even if the other side still sends its own.
		for (bool fromServer : {true, false})
		{
			Session s(address);
			s.connect();
			CHECK(s.waitConnected(0));
			CHECK(s.wait([&]() { return !s.server.getPeers().empty(); }));
			PeerId peer = s.server.getPeers().at(0);
			std::vector<Event> &events = fromServer ? s.clientEvents[0] : s.serverEvents;
			for (int i = 0; i < 40; i++)
				fromServer ? s.server.send(peer, Message(60000)) : s.clients[0].send(Message(60000));
			fromServer ? s.server.disconnect(peer, "bye") : s.clients[0].disconnect("bye");
			// ENet sends slowly for several seconds if the times between updates vary.
			CHECK(s.wait([&]()
			{
				// The side that disconnects is always updated right before the other
				// one sends.
				while (auto e = s.server.poll())
					s.serverEvents.push_back(*e);
				fromServer ? s.clients[0].send(Message(1000)) : s.server.send(peer, Message(1000));
				return !filter<Disconnected>(events).empty();
			}, 30));
			CHECK_EQ(filter<Received>(events).size(), 40u);
			CHECK_EQ(filter<Disconnected>(events).at(0).reason, DisconnectReason::Closed);
			CHECK_EQ(filter<Disconnected>(events).at(0).message, "bye");
		}
	});
}

#ifndef _WIN32
// Windows can discard data that was not read yet when a connection is reset.
TEST(network, sendingToClosedServer)
{
	forEachAddress([](const std::string &address)
	{
		Session s(address);
		s.connect();
		CHECK(s.waitConnected(0));
		CHECK(s.wait([&]() { return !s.server.getPeers().empty(); }));
		// The connection is reset because the server does not read this message.
		s.clients[0].send(Message(1000));
		s.clients[0].poll();
		timer::sleep(0.05);
		s.server.broadcast({1});
		s.server.close("bye");
		timer::sleep(0.05);
		s.clients[0].send(Message(1000));
		CHECK(s.wait([&]() { return !filter<Disconnected>(s.clientEvents[0]).empty(); }));
		CHECK_EQ(filter<Received>(s.clientEvents[0]).size(), 1u);
		CHECK_EQ(filter<Disconnected>(s.clientEvents[0]).at(0).message, "bye");
	});
}
#endif

TEST(network, replacedClients)
{
	forEachAddress([](const std::string &address)
	{
		// Clients that leave or give up do not keep others from connecting.
		const int COUNT = 24;
		ServerSettings settings;
		settings.maxPeers = COUNT;
		Session s(address, settings);
		for (int round = 0; round < 4; round++)
		{
			for (int i = 0; i < COUNT; i++)
				s.clients[s.connect()].disconnect();
			size_t first = s.clients.size();
			for (int i = 0; i < COUNT; i++)
				s.connect();
			bool isFull = s.wait([&]() { return s.server.getPeers().size() == (size_t) COUNT; });
			CHECK(isFull);
			if (!isFull)
				return;
			for (size_t i = first; i < s.clients.size(); i++)
			{
				CHECK(s.waitConnected(i));
				s.clients[i].disconnect();
			}
			CHECK(s.wait([&]() { return s.server.getPeers().empty(); }));
		}
	});
}

TEST(network, rejecting)
{
	forEachAddress([](const std::string &address)
	{
		ServerSettings settings;
		settings.version = "2";
		settings.maxPeers = 1;
		Session s(address, settings);
		s.connect();
		CHECK(s.wait([&]() { return !s.clientEvents[0].empty(); }));
		CHECK_EQ(filter<Disconnected>(s.clientEvents[0]).at(0).reason, DisconnectReason::VersionMismatch);

		ClientSettings correct;
		correct.version = "2";
		CHECK(s.waitConnected(s.connect(correct)));
		size_t extra = s.connect(correct);
		CHECK(s.wait([&]() { return !s.clientEvents[extra].empty(); }));
		CHECK_EQ(filter<Disconnected>(s.clientEvents[extra]).at(0).reason, DisconnectReason::ServerFull);
		CHECK_EQ(s.serverEvents.size(), 1u);

		// The slot is free again after disconnecting.
		s.clients[1].disconnect();
		CHECK(s.wait([&]() { return s.server.getPeers().empty(); }));
		CHECK(s.waitConnected(s.connect(correct)));
	});
}

TEST(network, unreachable)
{
	for (const char *address : {"memory://missing", "udp://127.0.0.1:9", "ws://127.0.0.1:9"})
	{
		if (!canConnect(std::string(address).substr(0, std::string(address).find(':'))))
			continue;
		ClientSettings settings;
		settings.timeout = 0.5;
		Client client = connect(address, settings);
		std::optional<Event> event;
		for (int i = 0; i < 3000 && !event; i++)
		{
			event = client.poll();
			timer::sleep(0.001);
		}
		CHECK(event && std::get<Disconnected>(*event).reason == DisconnectReason::Unreachable);
	}
	CHECK_THROWS(connect("no address"));
	CHECK_THROWS(connect("unknown://host"));
	if (canConnect("udp"))
	{
		CHECK_THROWS(connect("udp://host"));
		CHECK_THROWS(connect("udp://host:99999"));
		CHECK_THROWS(connect("udp://:80"));
	}
	Server server = newServer();
	server.listen("memory://name");
	CHECK_THROWS(server.listen("memory://name"));
}

TEST(network, conditions)
{
	// Lost and delayed messages do not change the order.
	Session s("memory://conditions");
	s.connect();
	CHECK(s.waitConnected(0));
	s.clients[0].setConditions({0.02, 0.05, 0.3});
	double start = timer::getTime();
	for (int i = 0; i < 300; i++)
	{
		s.clients[0].send(toMessage(i));
		s.clients[0].send(toMessage(i), Delivery::Unreliable, 1);
		s.update();
	}
	auto getChannel = [&](int channel)
	{
		std::vector<int> values;
		for (const Received &r : filter<Received>(s.serverEvents))
		{
			if (r.channel == channel)
				values.push_back(toInt(r.message));
		}
		return values;
	};
	CHECK(s.wait([&]() { return getChannel(0).size() == 300; }, 20));
	CHECK(timer::getTime() - start >= 0.02);
	std::vector<int> reliable = getChannel(0), unreliable = getChannel(1);
	CHECK(std::is_sorted(reliable.begin(), reliable.end()));
	CHECK(std::is_sorted(unreliable.begin(), unreliable.end()));
	CHECK(!unreliable.empty() && unreliable.size() < 290);
}

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)

// Forwards UDP packets, but loses some of them and changes their order.
class LossyNetwork
{
public:
	LossyNetwork(const Server &server, double loss, double maxDelay = 0.02)
		: proxy(createSocket())
		, loss(std::make_shared<std::atomic<double>>(loss))
	{
		std::string address = getClientAddress(server);
		int serverPort = std::stoi(address.substr(address.rfind(':') + 1));
		worker = thread::newThread([proxy = proxy, serverPort, loss = this->loss, maxDelay]() { run(proxy, serverPort, *loss, maxDelay); });
		worker.start();
	}

	~LossyNetwork()
	{
		*loss = -1;
		worker.wait();
		::close(proxy);
	}

	void setLoss(double value) { *loss = value; }
	std::string getAddress() const { return "udp://127.0.0.1:" + std::to_string(getPort(proxy)); }

	static int getPort(int socket)
	{
		sockaddr_in address = {};
		socklen_t length = sizeof(address);
		getsockname(socket, (sockaddr *) &address, &length);
		return ntohs(address.sin_port);
	}

	static int createSocket()
	{
		int result = socket(AF_INET, SOCK_DGRAM, 0);
		sockaddr_in address = getLocalAddress(0);
		CHECK(bind(result, (const sockaddr *) &address, sizeof(address)) == 0);
		return result;
	}

	static sockaddr_in getLocalAddress(int port)
	{
		sockaddr_in address = {};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		address.sin_port = htons((uint16_t) port);
		return address;
	}

private:
	static void run(int proxy, int serverPort, const std::atomic<double> &loss, double maxDelay)
	{
		sockaddr_in server = getLocalAddress(serverPort), client = {};
		math::RandomGenerator random = math::newRandomGenerator(1);
		std::multimap<double, std::pair<bool, std::string>> waiting;
		while (loss >= 0)
		{
			char buffer[2048];
			sockaddr_in from = {};
			socklen_t length = sizeof(from);
			ssize_t size;
			while ((size = recvfrom(proxy, buffer, sizeof(buffer), MSG_DONTWAIT, (sockaddr *) &from, &length)) >= 0)
			{
				bool fromServer = from.sin_port == server.sin_port;
				if (!fromServer)
					client = from;
				if (random.random() >= loss)
					waiting.insert({timer::getTime() + random.random() * maxDelay, {fromServer, std::string(buffer, (size_t) size)}});
			}
			for (; !waiting.empty() && waiting.begin()->first <= timer::getTime(); waiting.erase(waiting.begin()))
			{
				const auto &[toClient, packet] = waiting.begin()->second;
				const sockaddr_in &target = toClient ? client : server;
				sendto(proxy, packet.data(), packet.size(), 0, (const sockaddr *) &target, sizeof(target));
			}
			timer::sleep(0.0005);
		}
	}

	int proxy;
	std::shared_ptr<std::atomic<double>> loss;
	thread::Thread worker;
};

// Connects a client through this program, which can hold back, repeat and create
// datagrams.
class DatagramProxy
{
public:
	DatagramProxy(Session &session)
		: session(session)
		, proxy(LossyNetwork::createSocket())
	{
		std::string address = getClientAddress(session.server);
		server = LossyNetwork::getLocalAddress(std::stoi(address.substr(address.rfind(':') + 1)));
		session.connect("udp://127.0.0.1:" + std::to_string(LossyNetwork::getPort(proxy)));
		CHECK(session.wait([&]()
		{
			for (const std::string &datagram : receive())
				send(datagram);
			return session.clients[0].getState() == ClientState::Connected;
		}));
	}

	~DatagramProxy() { ::close(proxy); }

	// Returns the datagrams of the client, and forwards those of the server.
	std::vector<std::string> receive()
	{
		std::vector<std::string> result;
		char buffer[2048];
		sockaddr_in from = {};
		socklen_t length = sizeof(from);
		ssize_t size;
		while ((size = recvfrom(proxy, buffer, sizeof(buffer), MSG_DONTWAIT, (sockaddr *) &from, &length)) >= 0)
		{
			if (from.sin_port == server.sin_port)
				sendto(proxy, buffer, (size_t) size, 0, (const sockaddr *) &client, sizeof(client));
			else
			{
				client = from;
				result.emplace_back(buffer, (size_t) size);
			}
		}
		return result;
	}

	// Waits for the datagrams of the client, which some systems deliver after sending
	// returns, until no more arrive.
	std::vector<std::string> receiveAll()
	{
		std::vector<std::string> result;
		double last = timer::getTime();
		while (timer::getTime() - last < (result.empty() ? 5 : 0.1))
		{
			for (const std::string &datagram : receive())
			{
				result.push_back(datagram);
				last = timer::getTime();
			}
			timer::sleep(0.001);
		}
		return result;
	}

	void send(const std::string &datagram)
	{
		sendto(proxy, datagram.data(), datagram.size(), 0, (const sockaddr *) &server, sizeof(server));
	}

	void updateServer()
	{
		while (auto e = session.server.poll())
			session.serverEvents.push_back(*e);
		receive();
	}

	// Returns the median time of updates in which the server receives a datagram
	// several times. It does not depend on what else the computer does.
	double getUpdateTime(const std::string &datagram)
	{
		std::vector<double> times;
		for (int i = 0; i < 200; i++)
		{
			for (int j = 0; j < 20; j++)
				send(datagram);
			// The datagrams have to arrive before the update.
			timer::sleep(0.001);
			double start = timer::getTime();
			updateServer();
			times.push_back(timer::getTime() - start);
		}
		std::sort(times.begin(), times.end());
		return times[times.size() / 2];
	}

private:
	Session &session;
	int proxy;
	sockaddr_in server = {}, client = {};
};

TEST(network, repeatedDatagrams)
{
	// Someone can hold back the first message and repeat others, which wait for it.
	// This must not take much longer than repeating messages that arrived.
	const int COUNT = 2000;
	Session s("udp://*:0");
	DatagramProxy proxy(s);
	for (int i = 0; i < COUNT; i++)
		s.clients[0].send(toMessage(i));
	s.clients[0].poll();
	std::vector<std::string> datagrams = proxy.receiveAll();
	CHECK(datagrams.size() > 10);
	for (size_t i = 1; i < datagrams.size(); i++)
		proxy.send(datagrams[i]);
	double waitingTime = proxy.getUpdateTime(datagrams.at(1));
	CHECK(filter<Received>(s.serverEvents).empty());
	proxy.send(datagrams[0]);
	double arrivedTime = proxy.getUpdateTime(datagrams[1]);
	CHECK(waitingTime < arrivedTime * 10);

	// Every message arrives once and in order.
	std::vector<Received> received = filter<Received>(s.serverEvents);
	CHECK_EQ(received.size(), (size_t) COUNT);
	bool inOrder = true;
	for (size_t i = 0; i < received.size(); i++)
		inOrder = inOrder && toInt(received[i].message) == (int) i;
	CHECK(inOrder);
}

TEST(network, overlappingFragments)
{
	// Messages wait, and then the fragments of another one have the same sequence
	// numbers. They must not stay in the list that is searched for new ones.
	const int COUNT = 6000, CHANNEL = 1;
	Session s("udp://*:0");
	DatagramProxy proxy(s);
	s.clients[0].send({1});
	s.clients[0].poll();
	// The first two bytes identify the connection. The highest bit adds a time.
	std::string header = proxy.receiveAll().at(0).substr(0, 2);
	header[0] &= 0x7F;

	auto write = [](std::string &datagram, uint32_t value, int bytes)
	{
		for (int i = bytes - 1; i >= 0; i--)
			datagram += (char) (value >> (i * 8));
	};
	// Sends the commands that a function adds, with several in each datagram.
	auto sendAll = [&](int count, const std::function<void(std::string &, int)> &add)
	{
		std::string datagram = header;
		for (int i = 0; i < count; i++)
		{
			add(datagram, i);
			if (datagram.size() < 1300 && i < count - 1)
				continue;
			proxy.send(datagram);
			proxy.updateServer();
			datagram = header;
		}
	};
	auto addMessage = [&](std::string &datagram, int number)
	{
		write(datagram, 6, 1);
		write(datagram, CHANNEL, 1);
		write(datagram, number, 2);
		write(datagram, 0, 2);
	};
	auto repeat = [&](int number)
	{
		std::string datagram = header;
		while (datagram.size() < 1300)
			addMessage(datagram, number);
		return datagram;
	};

	int fragments = COUNT + 10;
	sendAll(1, [&](std::string &datagram, int) { addMessage(datagram, fragments + 30); });
	sendAll(COUNT, [&](std::string &datagram, int i) { addMessage(datagram, i + 2); });
	sendAll(fragments, [&](std::string &datagram, int i)
	{
		write(datagram, 8, 1);
		write(datagram, CHANNEL, 1);
		write(datagram, i + 1, 2);
		write(datagram, 1, 2);
		write(datagram, 1, 2);
		write(datagram, fragments, 4);
		write(datagram, i, 4);
		write(datagram, fragments, 4);
		write(datagram, i, 4);
		// The first byte is the type of a reliable message and its channel.
		write(datagram, i == 0 ? CHANNEL << 4 | 3 : 0, 1);
	});
	std::vector<Received> received;
	double end = timer::getTime() + 5;
	while ((received = filter<Received>(s.serverEvents)).empty() && timer::getTime() < end)
		proxy.updateServer();
	CHECK_EQ(received.size(), 1u);
	CHECK_EQ(received.at(0).message.size(), (size_t) fragments - 1);
	double waitingTime = proxy.getUpdateTime(repeat(fragments + 2));
	double arrivedTime = proxy.getUpdateTime(repeat(1));
	CHECK(waitingTime < arrivedTime * 10);
	CHECK_EQ(s.server.getPeers().size(), 1u);
}

TEST(network, packetLoss)
{
	// More small reliable messages than the other side can store while it waits for
	// one that was lost.
	Session s("udp://*:0");
	LossyNetwork network(s.server, 0.1);
	s.connect(network.getAddress());
	CHECK(s.waitConnected(0));
	const int COUNT = 25000;
	for (int i = 0; i < COUNT; i++)
	{
		s.server.broadcast(toMessage(i));
		if (i % 500 == 0)
			s.update();
	}
	int next = 0, unreliable = 0;
	bool ordered = true;
	CHECK(s.wait([&]()
	{
		for (const Received &r : filter<Received>(s.clientEvents[0]))
		{
			if (r.message.size() == 4)
				ordered = ordered && toInt(r.message) == next++;
			else
				unreliable++;
		}
		s.clientEvents[0].clear();
		s.server.broadcast(Message(900), Delivery::Unreliable);
		return next == COUNT;
	}, 30));
	CHECK(ordered);
	CHECK(unreliable > 0);
	CHECK_EQ(s.clients[0].getState(), ClientState::Connected);
	CHECK(filter<Disconnected>(s.serverEvents).empty());
}

TEST(network, closingWithPacketLoss)
{
	// Everything that was sent before disconnecting arrives, in every channel.
	Session s("udp://*:0");
	LossyNetwork network(s.server, 0.1);
	s.connect(network.getAddress());
	CHECK(s.waitConnected(0));
	const int COUNT = 8000;
	for (int i = 0; i < COUNT; i++)
	{
		s.server.broadcast(toMessage(i), Delivery::Reliable, i % CHANNEL_COUNT);
		if (i % 500 == 0)
			s.update();
	}
	s.server.disconnect(s.server.getPeers().at(0), "bye");
	CHECK(s.wait([&]() { return !filter<Disconnected>(s.clientEvents[0]).empty(); }, 30));
	CHECK_EQ(filter<Disconnected>(s.clientEvents[0]).at(0).message, "bye");
	std::vector<int> next(CHANNEL_COUNT);
	bool ordered = true;
	auto received = filter<Received>(s.clientEvents[0]);
	for (const Received &r : received)
		ordered = ordered && toInt(r.message) == next[r.channel]++ * CHANNEL_COUNT + r.channel;
	CHECK(ordered);
	CHECK_EQ(received.size(), (size_t) COUNT);

	LossyNetwork second(s.server, 0.1);
	s.connect(second.getAddress());
	CHECK(s.waitConnected(1));
	for (int i = 0; i < 100; i++)
		s.clients[1].send(Message(1000), Delivery::Reliable, 5);
	s.clients[1].disconnect();
	s.serverEvents.clear();
	CHECK(s.wait([&]() { return !filter<Disconnected>(s.serverEvents).empty(); }, 30));
	CHECK_EQ(filter<Received>(s.serverEvents).size(), 100u);
}

TEST(network, lostClients)
{
	// Clients that vanish while messages wait for a lost one do not affect the next
	// ones, which use the same resources.
	ServerSettings settings;
	settings.maxPeers = 1;
	settings.timeout = 1.5;
	Session s("udp://*:0", settings);
	for (int i = 0; i < 3; i++)
	{
		LossyNetwork network(s.server, 0);
		size_t client = s.connect(network.getAddress());
		CHECK(s.waitConnected(client));
		network.setLoss(0.5);
		for (int j = 0; j < 500; j++)
			s.clients[client].send(Message(500));
		s.wait([]() { return false; }, 0.05);
		network.setLoss(1);
		CHECK(s.wait([&]() { return s.server.getPeers().empty(); }));

		size_t next = s.connect();
		CHECK(s.waitConnected(next));
		s.serverEvents.clear();
		s.clients[next].send({1});
		CHECK(s.wait([&]() { return !filter<Received>(s.serverEvents).empty(); }));
		s.clients[next].disconnect();
		CHECK(s.wait([&]() { return s.server.getPeers().empty(); }));
	}
}

TEST(network, largeMessages)
{
	// A message that takes longer than the timeout arrives, also after closing.
	ServerSettings settings;
	settings.timeout = 4;
	settings.maxMessageSize = 4000000;
	ClientSettings clientSettings;
	clientSettings.timeout = settings.timeout;
	clientSettings.maxMessageSize = settings.maxMessageSize;
	Session s("udp://*:0", settings);
	LossyNetwork network(s.server, 0.02, 0.15);
	s.connect(network.getAddress(), clientSettings);
	CHECK(s.waitConnected(0));
	double start = timer::getTime();
	s.server.broadcast(Message(4000000));
	s.server.disconnect(s.server.getPeers().at(0), "bye");
	CHECK(s.wait([&]() { return !filter<Disconnected>(s.clientEvents[0]).empty(); }, 60));
	CHECK(timer::getTime() - start > settings.timeout);
	CHECK_EQ(filter<Received>(s.clientEvents[0]).size(), 1u);
	CHECK_EQ(filter<Disconnected>(s.clientEvents[0]).at(0).message, "bye");
}

TEST(network, refusedMessages)
{
	// The client does not accept messages of this size, so later ones cannot arrive.
	// The connection ends instead of waiting forever.
	ServerSettings settings;
	settings.timeout = 1.5;
	Session s("udp://*:0", settings);
	ClientSettings clientSettings;
	clientSettings.maxMessageSize = 1000;
	s.connect(clientSettings);
	CHECK(s.waitConnected(0));
	s.server.broadcast(Message(60000));
	double next = 0;
	CHECK(s.wait([&]()
	{
		if (timer::getTime() > next)
		{
			s.server.broadcast({1}, Delivery::Reliable, 1);
			next = timer::getTime() + 0.05;
		}
		return !filter<Disconnected>(s.serverEvents).empty();
	}, 15));
	CHECK(s.wait([&]() { return !filter<Disconnected>(s.clientEvents[0]).empty(); }));
}

TEST(network, emptyDatagrams)
{
	// Datagrams without data do not keep the server from receiving others.
	Session s("udp://*:0");
	s.connect();
	CHECK(s.waitConnected(0));
	std::string address = getClientAddress(s.server);
	sockaddr_in target = LossyNetwork::getLocalAddress(std::stoi(address.substr(address.rfind(':') + 1)));
	int attacker = LossyNetwork::createSocket();
	for (int i = 0; i < 100; i++)
	{
		for (int j = 0; j < 20; j++)
			sendto(attacker, "", 0, 0, (const sockaddr *) &target, sizeof(target));
		s.clients[0].send({1});
		s.update();
	}
	::close(attacker);
	int updates = 0;
	CHECK(s.wait([&]() { updates++; return filter<Received>(s.serverEvents).size() == 100; }));
	CHECK(updates < 100);
}

TEST(network, largeUnreliableMessages)
{
	// Parts of these are lost, so they wait until newer ones arrive.
	Session s("udp://*:0");
	LossyNetwork network(s.server, 0.05);
	s.connect(network.getAddress());
	CHECK(s.waitConnected(0));
	for (int i = 0; i < 100; i++)
	{
		for (int channel = 0; channel < CHANNEL_COUNT; channel++)
			s.server.broadcast(Message(60000), Delivery::Unreliable, channel);
		s.server.broadcast(toMessage(i));
		s.wait([]() { return false; }, 0.01);
	}
	auto countReliable = [&]()
	{
		auto received = filter<Received>(s.clientEvents[0]);
		return std::count_if(received.begin(), received.end(), [](const Received &r) { return r.message.size() == 4; });
	};
	CHECK(s.wait([&]() { return countReliable() == 100; }, 20));
	CHECK_EQ(s.clients[0].getState(), ClientState::Connected);
}

#endif

TEST(network, timeouts)
{
	forEachAddress([](const std::string &address)
	{
		// The client stops answering without disconnecting.
		ServerSettings settings;
		settings.timeout = 0.5;
		Session s(address, settings);
		Client client = connect(getClientAddress(s.server));
		CHECK(s.wait([&]() { client.poll(); return client.getState() == ClientState::Connected; }));
		CHECK(s.wait([&]() { return s.server.getPeers().empty(); }));
		CHECK_EQ(filter<Disconnected>(s.serverEvents).at(0).reason, DisconnectReason::Lost);
	});
}

TEST(network, severalTransports)
{
	// Clients with different kinds of connections are the same to the server.
	Server server = newServer();
	std::vector<Client> clients;
	forEachAddress([&](const std::string &address)
	{
		server.listen(address);
		clients.push_back(connect(getClientAddress(server, clients.size())));
	});
	size_t connected = 0, received = 0;
	for (int i = 0; i < 5000 && received < clients.size(); i++)
	{
		while (auto e = server.poll())
		{
			if (std::holds_alternative<Connected>(*e) && ++connected == clients.size())
				server.broadcast({1});
		}
		for (Client &client : clients)
		{
			while (auto e = client.poll())
				received += std::holds_alternative<Received>(*e);
		}
		timer::sleep(0.001);
	}
	CHECK_EQ(received, clients.size());
}

TEST(network, threads)
{
	if (!thread::isSupported())
		SKIP("threads are not supported");
	forEachAddress([](const std::string &address)
	{
		// The server is only used in its own thread.
		thread::Channel addresses = thread::newChannel();
		thread::Thread worker = thread::newThread([=]() mutable
		{
			Server server = newServer();
			server.listen(address);
			addresses.push(getClientAddress(server));
			while (true)
			{
				while (auto e = server.poll())
				{
					if (auto received = std::get_if<Received>(&*e))
						server.send(received->peer, received->message);
					else if (std::holds_alternative<Disconnected>(*e))
						return;
				}
				timer::sleep(0.001);
			}
		});
		worker.start();
		Client client = connect(addresses.demand<std::string>());
		int next = 0;
		for (int i = 0; i < 5000 && next < 100; i++)
		{
			while (auto e = client.poll())
			{
				auto received = std::get_if<Received>(&*e);
				if (received && toInt(received->message) == next)
					next++;
				if (std::holds_alternative<Connected>(*e) || received)
					client.send(toMessage(next));
			}
			timer::sleep(0.001);
		}
		CHECK_EQ(next, 100);
		client.disconnect();
		worker.wait();
		CHECK_EQ(worker.getError(), "");
	});
}

// Hands packets to the engine that did not come from the engine.
class FakeTransport : public Transport
{
public:
	static inline std::vector<std::vector<Message>> connections;
	static inline int open = 0;

	void update(Handler &handler) override
	{
		for (const std::vector<Message> &packets : std::exchange(connections, {}))
		{
			open++;
			handler.connected(++lastId, "fake");
			for (const Message &packet : packets)
				handler.received(lastId, packet.data(), packet.size());
			if (lastId % 2 == 0)
				handler.disconnected(lastId, "gone");
			// Events of unknown connections are ignored.
			handler.received(lastId + 1000, "x", 1);
			handler.disconnected(lastId + 1000, "");
		}
	}
	void send(ConnectionId, const void *, size_t, Delivery, int) override {}
	void close(ConnectionId) override { open--; }

private:
	ConnectionId lastId = 0;
};

static std::unique_ptr<Transport> openFake(const std::string &, const TransportSettings &)
{
	return std::make_unique<FakeTransport>();
}

TEST(network, invalidPackets)
{
	registerTransport("fake", {openFake, openFake});
	CHECK(canConnect("fake") && canListen("fake"));

	Writer hello;
	hello.write<uint8_t>(0);
	hello.write<uint32_t>(0x31565246);
	hello.write("");
	hello.write(Message());
	const Message welcome = {1};
	math::RandomGenerator random = math::newRandomGenerator(1234);
	auto getPackets = [&](const Message &start)
	{
		std::vector<Message> packets;
		if (random.random(4) != 0)
			packets.push_back(start);
		for (int i = random.random(5); i > 0; i--)
		{
			Message packet((size_t) random.random(20));
			for (uint8_t &byte : packet)
				byte = (uint8_t) random.random(256);
			if (!packet.empty() && random.random(2) == 0)
				packet[0] = (uint8_t) random.random(7);
			packets.push_back(packet);
		}
		return packets;
	};

	ServerSettings settings;
	settings.maxPeers = 100000;
	settings.maxMessageSize = 1000;
	Server server = newServer(settings);
	server.listen("fake://");
	FakeTransport::connections = {
		{{}}, {{0}}, {{0xFF}}, {{1}}, {{3, 1, 2}}, {{2, 0, 0, 0, 0, 0}},
		{hello, {0xFF}}, {hello, hello}, {hello, {4}}, {hello, {2, 99, 0, 0, 0, 0}}, {hello, {5, 1}},
		{hello, {6, 0, 0, 0, 0, 0, 0, 0xF0, 0x7F}}, {hello, Message(2000, 3)},
	};
	std::map<PeerId, int> connected;
	size_t invalid = 0;
	while (auto e = server.poll())
	{
		if (auto d = std::get_if<Disconnected>(&*e))
			invalid += d->reason == DisconnectReason::InvalidData;
	}
	CHECK_EQ(invalid, 7u);
	CHECK(server.getPeers().empty());

	for (int i = 0; i < 20000; i++)
		FakeTransport::connections.push_back(getPackets(hello));
	bool consistent = true;
	while (auto e = server.poll())
	{
		std::visit([&](const auto &event)
		{
			using E = std::decay_t<decltype(event)>;
			int &state = connected[event.peer];
			consistent = consistent && state == (std::is_same_v<E, Connected> ? 0 : 1);
			state = std::is_same_v<E, Disconnected> ? 2 : 1;
		}, *e);
	}
	CHECK(consistent);
	CHECK(connected.size() > 10000);
	size_t open = 0;
	for (const auto &peer : connected)
		open += peer.second == 1;
	CHECK_EQ(open, server.getPeers().size());

	for (int i = 0; i < 2000; i++)
	{
		FakeTransport::connections = {getPackets(welcome)};
		Client client = connect("fake://");
		int ends = 0;
		while (auto e = client.poll())
			ends += std::holds_alternative<Disconnected>(*e);
		consistent = consistent && ends == (client.getState() == ClientState::Disconnected ? 1 : 0);
	}
	CHECK(consistent);
}
