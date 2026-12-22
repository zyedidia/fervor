#include <fervor/fervor.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

using namespace fervor;
using keyboard::Key;
using network::Delivery;
using network::PeerId;

// Players move around and collect coins.
//
//   multiplayer                 plays and lets others join
//   multiplayer connect <url>   joins another player or a server
//   multiplayer server          runs a server without a window
//
// The web version always joins, by default a server on the same computer.

static const char *VERSION = "multiplayer 1";
static const double TICK_RATE = 30;
static const float WIDTH = 800, HEIGHT = 600, SPEED = 250, SIZE = 30;

enum class MessageType : uint8_t
{
	// The id of the player, sent to them after they join.
	Welcome,
	// The direction that a player moves in.
	Input,
	// Everything that can be seen.
	State,
};

struct Player
{
	std::string name;
	Vec2 position, direction;
	uint16_t score = 0;
};

// The rules of the game. This never uses graphics, so it works in a server.
class World
{
public:
	World(const std::vector<std::string> &addresses)
	{
		network::ServerSettings settings;
		settings.version = VERSION;
		settings.maxPeers = 16;
		server = network::newServer(settings);
		for (const std::string &address : addresses)
		{
			if (network::canListen(address.substr(0, address.find(':'))))
				server.listen(address);
		}
		placeCoin();
	}

	void update(double dt)
	{
		while (std::optional<network::Event> event = server.poll())
		{
			if (auto connected = std::get_if<network::Connected>(&*event))
				join(*connected);
			else if (auto disconnected = std::get_if<network::Disconnected>(&*event))
				players.erase(disconnected->peer);
			else if (auto received = std::get_if<network::Received>(&*event))
				receive(*received);
		}

		for (auto &[id, player] : players)
		{
			player.position += player.direction * (float) (SPEED * dt);
			player.position.x = std::clamp(player.position.x, SIZE, WIDTH - SIZE);
			player.position.y = std::clamp(player.position.y, SIZE, HEIGHT - SIZE);
			Vec2 distance = player.position - coin;
			if (std::hypot(distance.x, distance.y) < SIZE)
			{
				player.score++;
				placeCoin();
			}
		}
		sendState();
	}

	const network::Server &getServer() const { return server; }

private:
	void join(const network::Connected &event)
	{
		network::Reader reader(event.login);
		Player player;
		player.name = reader.read<std::string>().substr(0, 16);
		player.position = getRandomPosition();
		if (!reader.isComplete())
			return server.disconnect(event.peer, "Invalid login.");
		players[event.peer] = player;

		network::Writer writer;
		writer.write(MessageType::Welcome);
		writer.write(event.peer);
		server.send(event.peer, writer);
	}

	void receive(const network::Received &event)
	{
		network::Reader reader(event.message);
		if (reader.read<MessageType>() != MessageType::Input)
			return;
		// Players decide where to go, but not how fast.
		auto x = (float) reader.read<int8_t>(), y = (float) reader.read<int8_t>();
		Vec2 direction = {std::clamp(x, -1.0f, 1.0f), std::clamp(y, -1.0f, 1.0f)};
		auto player = players.find(event.peer);
		if (reader.isComplete() && player != players.end())
			player->second.direction = direction;
	}

	void sendState()
	{
		network::Writer writer;
		writer.write(MessageType::State);
		writer.write(coin);
		writer.writeSize(players.size());
		for (const auto &[id, player] : players)
		{
			writer.write(id);
			writer.write(player.name);
			writer.write(player.position);
			writer.write(player.score);
		}
		// The next state replaces this one, so it does not matter if one is lost.
		server.broadcast(writer, Delivery::Unreliable);
	}

	void placeCoin() { coin = getRandomPosition(); }

	static Vec2 getRandomPosition()
	{
		return {(float) math::random(50, (int) WIDTH - 50), (float) math::random(50, (int) HEIGHT - 50)};
	}

	network::Server server;
	std::map<PeerId, Player> players;
	Vec2 coin;
};

class Multiplayer : public Game
{
	void conf(Config &config) override
	{
		config.window.title = "Multiplayer";
		config.tickRate = TICK_RATE;
		isServer = !config.args.empty() && config.args[0] == "server";
		if (isServer)
		{
			config.modules.window = false;
			config.modules.audio = false;
			config.console = true;
		}
	}

	void load(const std::vector<std::string> &args) override
	{
		std::string address = "memory://local";
		if (args.size() >= 2 && args[0] == "connect")
			address = args[1];
		else if (!network::canListen("udp"))
			address = "ws://localhost:27016";
		else
		{
			// The player who hosts the game connects in memory.
			world.emplace(std::vector<std::string>{"udp://*:27015", "ws://*:27016", address});
			for (const std::string &listening : world->getServer().getListenAddresses())
				std::printf("Listening at %s\n", listening.c_str());
			std::fflush(stdout);
		}
		if (isServer)
			return;

		network::ClientSettings settings;
		settings.version = VERSION;
		network::Writer login;
		login.write("Player " + std::to_string(math::random(100, 1000)));
		settings.login = login;
		client = network::connect(address, settings);
		status = "Connecting to " + address;
	}

	void update(double dt) override
	{
		if (world)
			world->update(dt);
		if (!client)
			return;

		network::Writer input;
		input.write(MessageType::Input);
		input.write((int8_t) (keyboard::isDown(Key::Right, Key::D) - keyboard::isDown(Key::Left, Key::A)));
		input.write((int8_t) (keyboard::isDown(Key::Down, Key::S) - keyboard::isDown(Key::Up, Key::W)));
		client.send(input, Delivery::Unreliable);

		while (std::optional<network::Event> event = client.poll())
		{
			if (std::holds_alternative<network::Connected>(*event))
				status = "Move with the arrow keys";
			else if (auto disconnected = std::get_if<network::Disconnected>(&*event))
				status = std::string("Disconnected: ") + disconnected->message;
			else if (auto received = std::get_if<network::Received>(&*event))
				receive(received->message);
		}
	}

	void receive(const network::Message &message)
	{
		network::Reader reader(message);
		MessageType type = reader.read<MessageType>();
		if (type == MessageType::Welcome)
			id = reader.read<PeerId>();
		else if (type == MessageType::State)
		{
			// The positions are drawn between the last two states.
			previous = std::move(players);
			players.clear();
			coin = reader.read<Vec2>();
			for (size_t count = reader.readSize(); count > 0 && reader.isValid(); count--)
			{
				PeerId player = reader.read<PeerId>();
				Player &p = players[player];
				p.name = reader.read<std::string>();
				p.position = reader.read<Vec2>();
				p.score = reader.read<uint16_t>();
			}
		}
	}

	void draw() override
	{
		graphics::setColor(1, 0.8f, 0.2f);
		graphics::circle(graphics::DrawMode::Fill, coin.x, coin.y, 10);
		for (const auto &[player, p] : players)
		{
			auto last = previous.find(player);
			Vec2 from = last != previous.end() ? last->second.position : p.position;
			Vec2 position = from + (p.position - from) * (float) timer::getTickFraction();
			graphics::setColor(player == id ? Color(0.4f, 0.8f, 1) : Color(0.9f, 0.5f, 0.5f));
			graphics::rectangle(graphics::DrawMode::Fill, position.x - SIZE / 2, position.y - SIZE / 2, SIZE, SIZE);
			graphics::setColor(1, 1, 1);
			graphics::printf(p.name + ": " + std::to_string(p.score), position.x - 60, position.y - 40, 120, graphics::AlignMode::Center);
		}
		graphics::setColor(1, 1, 1);
		graphics::print(status, 10, 10);
		if (client.getState() == network::ClientState::Connected)
			graphics::print("Ping: " + std::to_string((int) (client.getStats().ping * 1000)) + " ms", 10, 30);
	}

	void keyPressed(Key key, keyboard::Scancode, bool) override
	{
		if (key == Key::Escape)
			event::quit();
	}

	bool isServer = false;
	std::optional<World> world;
	network::Client client;
	std::string status;

	PeerId id = 0;
	std::map<PeerId, Player> players, previous;
	Vec2 coin;
};

FERVOR_MAIN(Multiplayer)
