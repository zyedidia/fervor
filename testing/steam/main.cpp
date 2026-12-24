#include "stub.h"

#include "fervor/steam_api.h"

#include <fervor/fervor.h>

#include <cstdio>
#include <functional>
#include <iterator>

using namespace fervor;
using namespace fervor::sessions;

static int failures = 0;

static void check(bool passed, const char *message)
{
	std::printf("%s %s\n", passed ? "pass" : "FAIL", message);
	failures += passed ? 0 : 1;
}

static void completeJoin(uint64_t call, uint64_t id, uint32_t response = steam::LOBBY_ENTER_SUCCESS)
{
	stubComplete(call, steam::CALLBACK_LOBBY_ENTERED, steam::LobbyEntered{id, 0, false, response});
}

static void completeCreate(uint64_t call, uint64_t id)
{
	stubComplete(call, steam::CALLBACK_LOBBY_CREATED, steam::LobbyCreated{steam::RESULT_OK, id});
}

static void sendMember(uint64_t lobby, uint64_t member, uint32_t change)
{
	stubSend(steam::CALLBACK_LOBBY_CHAT_UPDATED, steam::LobbyChatUpdated{lobby, member, member, change});
}

// Returns the types of the waiting events.
static std::string pollAll()
{
	static const char *names[] = {"Joined", "JoinFailed", "Listed", "ListFailed", "Invited",
		"PlayerJoined", "PlayerLeft", "PlayerChanged", "HostChanged", "ValuesChanged", "Left"};
	static_assert(std::size(names) == std::variant_size_v<Event>);
	std::string result;
	while (std::optional<Event> event = poll())
		result += std::string(names[event->index()]) + " ";
	return result;
}

static bool expect(const std::string &events, const std::string &calls)
{
	std::string actualEvents = pollAll(), actualCalls = stubTakeCalls();
	if (actualEvents == events && actualCalls == calls)
		return true;
	std::printf("events: %s\ncalls: %s\n", actualEvents.c_str(), actualCalls.c_str());
	return false;
}

// Steam sends events between the steps.
static const std::vector<std::function<void()>> steps = {
	[]
	{
		join("5");
		join("5");
		check(expect("", "join5 "), "joining twice sends one request");
		completeJoin(stubGetLastCall(), 5);
	},
	[]
	{
		check(expect("Joined ", "") && getId() == "5", "joining");
		join("5");
		check(expect("Joined ", ""), "joining the current session keeps it");
		leave();
		check(expect("", "leave5 ") && !isJoined(), "leaving");
		join("5");
		leave();
		join("5");
		check(expect("", "join5 "), "a request waits for the previous one");
		completeJoin(stubGetLastCall(), 5);
	},
	[]
	{
		check(expect("", "leave5 join5 "), "a replaced request is left before the next one");
		completeJoin(stubGetLastCall(), 5);
	},
	[]
	{
		check(expect("Joined ", ""), "the last request counts");
		create();
		leave();
		stubTakeCalls();
		completeCreate(stubGetLastCall(), 6);
	},
	[]
	{
		check(expect("", "leave6 ") && !isJoined(), "leaving before the result");
		create({Visibility::Public, 4, {{"refused", "value"}}});
		stubTakeCalls();
		completeCreate(stubGetLastCall(), 7);
	},
	[]
	{
		check(expect("JoinFailed ", "leave7 ") && !isJoined(), "values that Steam refuses");
		join("8");
		list();
		stubTakeCalls();
		stubComplete(stubGetLastCall(), steam::CALLBACK_LOBBY_LIST, nullptr, sizeof(steam::LobbyList));
	},
	[]
	{
		check(expect("ListFailed ", ""), "a list that fails while joining");
		completeJoin(stubGetLastCall() - 1, 8, 2);
	},
	[]
	{
		check(expect("JoinFailed ", ""), "a session that cannot be joined");
		stubSetRejecting(true);
		join("9");
		list();
		stubSetRejecting(false);
		check(expect("JoinFailed ListFailed ", "join9 list "), "requests that are rejected immediately");
		create();
		stubTakeCalls();
		completeCreate(stubGetLastCall(), 10);
	},
	[]
	{
		check(expect("Joined ", "") && isHost() && getAddress() == "steam://1", "creating");
		sendMember(10, STUB_USER, steam::MEMBER_ENTERED);
		sendMember(10, STUB_OTHER, steam::MEMBER_ENTERED);
		sendMember(11, STUB_OTHER, steam::MEMBER_ENTERED);
		stubSend(steam::CALLBACK_PERSONA_CHANGED, steam::PersonaChanged{STUB_OTHER, 0x0400});
		stubSend(steam::CALLBACK_PERSONA_CHANGED, steam::PersonaChanged{3, 0x0001});
		stubSend(steam::CALLBACK_LOBBY_DATA_UPDATED, steam::LobbyDataUpdated{10, 10, 1});
	},
	[]
	{
		check(expect("PlayerJoined PlayerChanged ValuesChanged ", ""), "events of the session");
		sendMember(10, STUB_OTHER, 2);
	},
	[]
	{
		check(expect("PlayerLeft ", ""), "a player who leaves");
		stubSetOwner(STUB_OTHER);
	},
	[]
	{
		check(expect("HostChanged ", "") && !isHost() && getAddress() == "steam://2", "a new host");
		stubSetOwner(STUB_USER);
		stubSend(steam::CALLBACK_JOIN_REQUESTED, steam::JoinRequested{12, STUB_OTHER});
		sendMember(10, STUB_OTHER, 2);
		stubSend(steam::CALLBACK_LOBBY_KICKED, steam::LobbyKicked{10, 10, 1});
	},
	[]
	{
		check(expect("Invited Left ", "leave10 ") && !isJoined(), "losing a session drops its events");
		create();
		stubTakeCalls();
		completeCreate(stubGetLastCall(), 13);
	},
	[]
	{
		check(expect("Joined ", ""), "a session after losing one");
		stubSend(steam::CALLBACK_SERVERS_DISCONNECTED, int32_t(3));
	},
	[]
	{
		check(!isJoined() && expect("Left ", "leave13 "), "losing the connection to Steam");
		create();
		stubTakeCalls();
		completeCreate(stubGetLastCall(), 13);
	},
	[] { stubSend(steam::CALLBACK_SERVERS_DISCONNECTED, int32_t(3)); },
	[]
	{
		check(!isJoined() && stubTakeCalls() == "leave13 ", "losing the connection without polling");
		join("14");
		check(expect("", "join14 "), "joining drops an old Left event");
		completeJoin(stubGetLastCall(), 14);
		list();
		stubTakeCalls();
		stubComplete(stubGetLastCall(), steam::CALLBACK_LOBBY_LIST, steam::LobbyList{2});
	},
	[] { check(expect("Joined Listed ", ""), "a session and a list at the end"); },
};

class StubGame : public Game
{
	void conf(Config &config) override
	{
		config.identity = "fervor-tests";
		config.errorScreen = false;
		config.modules.window = false;
		config.modules.audio = false;
	}

	void load(const std::vector<std::string> &) override
	{
		check(steam::isSupported() && steam::start() && isSupported(), "starting");
	}

	void update(double) override
	{
		if (step < steps.size())
			steps[step++]();
		else
			event::quit();
	}

	size_t step = 0;
};

int main(int argc, char **argv)
{
	// The second time checks that nothing remains from the first.
	for (int i = 0; i < 2; i++)
	{
		run<StubGame>(argc, argv);
		check(stubTakeCalls() == "leave14 shutdown ", "leaving at the end");
		check(!isSupported(), "stopping");
	}
	return failures > 0 ? 1 : 0;
}
