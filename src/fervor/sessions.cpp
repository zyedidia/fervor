#include "internal.h"

#include "fervor/sessions.h"
#include "fervor/steam.h"
#include "steam_api.h"

#include <algorithm>
#include <deque>

namespace fervor
{
namespace sessions
{

// A call to create or join. The ID is 0 when creating.
struct Request
{
	uint64_t id = 0;
	int type = 0;
	int maxPlayers = 0;
	Values values;
};

static uint64_t lobby = 0;
static uint64_t host = 0;
// Only one request is sent at a time, so that Steam handles leaving a lobby before
// joining the next one.
static std::optional<Request> current;
static std::optional<Request> next;
static bool cancelled = false;
static uint64_t enterCall = 0;
static uint64_t listCall = 0;
static std::deque<Event> events;

static uint64_t parseId(const std::string &id)
{
	if (id.empty() || id.size() > 19 || id.find_first_not_of("0123456789") != std::string::npos)
		throw love::Exception("'%s' is not a Steam ID.", id.c_str());
	return std::stoull(id);
}

static const steam::Api &getJoinedApi()
{
	const steam::Api &api = steam::getStartedApi();
	if (!lobby)
		throw love::Exception("There is no session.");
	return api;
}

static Player getPlayer(uint64_t id)
{
	const steam::Api &api = steam::getStartedApi();
	return {std::to_string(id), api.getFriendName(api.getFriends(), id)};
}

static SessionInfo getInfo(uint64_t id)
{
	const steam::Api &api = steam::getStartedApi();
	steam::Matchmaking *matchmaking = api.getMatchmaking();
	SessionInfo info;
	info.id = std::to_string(id);
	info.players = api.getMemberCount(matchmaking, id);
	info.maxPlayers = api.getMemberLimit(matchmaking, id);
	char key[steam::MAX_LOBBY_KEY_LENGTH + 1];
	std::vector<char> value(steam::MAX_LOBBY_VALUE_LENGTH + 1);
	int count = api.getLobbyDataCount(matchmaking, id);
	for (int i = 0; i < count; i++)
	{
		if (api.getLobbyDataByIndex(matchmaking, id, i, key, sizeof(key), value.data(), (int) value.size()))
			info.values[key] = value.data();
	}
	return info;
}

static void send(Request request)
{
	const steam::Api &api = steam::getStartedApi();
	if (request.id)
		enterCall = api.joinLobby(api.getMatchmaking(), request.id);
	else
		enterCall = api.createLobby(api.getMatchmaking(), request.type, request.maxPlayers);
	cancelled = false;
	if (enterCall)
		current = std::move(request);
	else
		events.push_back(JoinFailed{"Steam did not accept the request."});
}

static void handleEntered(const void *data)
{
	const steam::Api &api = steam::getStartedApi();
	steam::Matchmaking *matchmaking = api.getMatchmaking();
	Request request = std::move(*current);
	current.reset();
	enterCall = 0;

	uint64_t id = 0;
	if (request.id && data)
	{
		auto entered = (const steam::LobbyEntered *) data;
		if (entered->response == steam::LOBBY_ENTER_SUCCESS)
			id = entered->lobby;
	}
	else if (data)
	{
		auto created = (const steam::LobbyCreated *) data;
		if (created->result == steam::RESULT_OK)
			id = created->lobby;
	}

	if (cancelled)
	{
		if (id)
			api.leaveLobby(matchmaking, id);
		if (next)
			send(*std::exchange(next, {}));
		return;
	}
	if (!id)
	{
		events.push_back(JoinFailed{request.id ? "The session does not exist anymore, is full, or cannot be joined." : "Steam could not create the session."});
		return;
	}
	for (const auto &value : request.values)
	{
		if (!value.second.empty() && !api.setLobbyData(matchmaking, id, value.first.c_str(), value.second.c_str()))
		{
			api.leaveLobby(matchmaking, id);
			events.push_back(JoinFailed{"Steam did not accept the values of the session."});
			return;
		}
	}
	lobby = id;
	host = api.getLobbyOwner(matchmaking, lobby);
	events.push_back(Joined{std::to_string(id)});
}

void handleResult(uint64_t call, const void *data)
{
	if (current && call == enterCall)
		handleEntered(data);
	else if (listCall && call == listCall)
	{
		listCall = 0;
		if (!data)
		{
			events.push_back(ListFailed{"Steam could not search for sessions."});
			return;
		}
		const steam::Api &api = steam::getStartedApi();
		Listed listed;
		uint32_t count = ((const steam::LobbyList *) data)->count;
		for (uint32_t i = 0; i < count; i++)
			listed.sessions.push_back(getInfo(api.getLobby(api.getMatchmaking(), (int) i)));
		events.push_back(std::move(listed));
	}
}

static void leaveLobby()
{
	const steam::Api &api = steam::getStartedApi();
	if (lobby)
		api.leaveLobby(api.getMatchmaking(), std::exchange(lobby, 0));
	// The other events are about the session that ended.
	events.erase(std::remove_if(events.begin(), events.end(), [](const Event &event)
	{
		return !std::holds_alternative<Listed>(event) && !std::holds_alternative<ListFailed>(event) && !std::holds_alternative<Invited>(event);
	}), events.end());
}

static void loseLobby()
{
	leaveLobby();
	events.push_back(Left{});
}

void handleCallback(int type, const void *data)
{
	if (type == steam::CALLBACK_JOIN_REQUESTED)
		events.push_back(Invited{std::to_string(((const steam::JoinRequested *) data)->lobby)});
	if (!lobby)
		return;

	if (type == steam::CALLBACK_LOBBY_DATA_UPDATED)
	{
		auto updated = (const steam::LobbyDataUpdated *) data;
		if (updated->lobby == lobby && updated->member == lobby && updated->success)
			events.push_back(ValuesChanged{});
	}
	else if (type == steam::CALLBACK_LOBBY_CHAT_UPDATED)
	{
		auto updated = (const steam::LobbyChatUpdated *) data;
		if (updated->lobby != lobby)
			return;
		bool entered = updated->change & steam::MEMBER_ENTERED;
		if (updated->member != steam::getUserId())
		{
			if (entered)
				events.push_back(PlayerJoined{getPlayer(updated->member)});
			else
				events.push_back(PlayerLeft{getPlayer(updated->member)});
		}
		else if (!entered)
			loseLobby();
	}
	else if (type == steam::CALLBACK_PERSONA_CHANGED)
	{
		auto changed = (const steam::PersonaChanged *) data;
		if (!(changed->changes & steam::PERSONA_NAME_CHANGES))
			return;
		Player changedPlayer = getPlayer(changed->player);
		for (const Player &player : getPlayers())
		{
			if (player.id == changedPlayer.id)
				events.push_back(PlayerChanged{player});
		}
	}
	else if (type == steam::CALLBACK_LOBBY_KICKED)
	{
		if (((const steam::LobbyKicked *) data)->lobby == lobby)
			loseLobby();
	}
	else if (type == steam::CALLBACK_SERVERS_DISCONNECTED)
		loseLobby();
}

// The owner of a lobby can become known later than the event that changes it.
void update()
{
	if (!lobby)
		return;
	const steam::Api &api = steam::getStartedApi();
	uint64_t owner = api.getLobbyOwner(api.getMatchmaking(), lobby);
	if (!owner || owner == host)
		return;
	if (std::exchange(host, owner))
		events.push_back(HostChanged{getPlayer(owner)});
}

void stop()
{
	leave();
	current.reset();
	enterCall = 0;
	listCall = 0;
	events.clear();
}

bool isSupported() { return steam::isStarted(); }

std::optional<Event> poll()
{
	if (events.empty())
		return {};
	Event event = std::move(events.front());
	events.pop_front();
	return event;
}

static void checkValue(const std::string &key, const std::string &value)
{
	if (key.empty() || key.size() > (size_t) steam::MAX_LOBBY_KEY_LENGTH || value.size() > (size_t) steam::MAX_LOBBY_VALUE_LENGTH)
		throw love::Exception("The key or value of a session is too long, or the key is empty.");
}

static void enter(Request request)
{
	leave();
	if (current)
		next = std::move(request);
	else
		send(std::move(request));
}

void create(const SessionSettings &settings)
{
	steam::getStartedApi();
	if (settings.maxPlayers < 1 || settings.maxPlayers > 250)
		throw love::Exception("A session can have 1 to 250 players.");
	for (const auto &value : settings.values)
		checkValue(value.first, value.second);
	int type = steam::LOBBY_PUBLIC;
	if (settings.visibility == Visibility::Private)
		type = steam::LOBBY_PRIVATE;
	else if (settings.visibility == Visibility::Friends)
		type = steam::LOBBY_FRIENDS;
	enter({0, type, settings.maxPlayers, settings.values});
}

void join(const std::string &id)
{
	steam::getStartedApi();
	uint64_t parsed = parseId(id);
	if (parsed == 0)
		throw love::Exception("'%s' is not a Steam ID.", id.c_str());
	if (parsed == lobby)
		events.push_back(Joined{std::to_string(parsed)});
	else if (!current || cancelled || current->id != parsed)
		enter({parsed});
}

void leave()
{
	leaveLobby();
	cancelled = current.has_value();
	next.reset();
}

void list(const Values &values, Distance distance)
{
	const steam::Api &api = steam::getStartedApi();
	for (const auto &value : values)
		checkValue(value.first, value.second);
	for (const auto &value : values)
		api.addStringFilter(api.getMatchmaking(), value.first.c_str(), value.second.c_str(), steam::LOBBY_COMPARISON_EQUAL);
	int filter = steam::DISTANCE_DEFAULT;
	if (distance == Distance::Far)
		filter = steam::DISTANCE_FAR;
	else if (distance == Distance::Worldwide)
		filter = steam::DISTANCE_WORLDWIDE;
	api.addDistanceFilter(api.getMatchmaking(), filter);
	api.addSlotsFilter(api.getMatchmaking(), 1);
	listCall = api.requestLobbyList(api.getMatchmaking());
	if (!listCall)
		events.push_back(ListFailed{"Steam did not accept the request."});
}

bool isJoined()
{
	steam::getStartedApi();
	return lobby != 0;
}

std::string getId()
{
	getJoinedApi();
	return std::to_string(lobby);
}

bool isHost()
{
	const steam::Api &api = getJoinedApi();
	return api.getLobbyOwner(api.getMatchmaking(), lobby) == steam::getUserId();
}

Player getHost()
{
	const steam::Api &api = getJoinedApi();
	return getPlayer(api.getLobbyOwner(api.getMatchmaking(), lobby));
}

std::vector<Player> getPlayers()
{
	const steam::Api &api = getJoinedApi();
	std::vector<Player> players;
	int count = api.getMemberCount(api.getMatchmaking(), lobby);
	for (int i = 0; i < count; i++)
		players.push_back(getPlayer(api.getMember(api.getMatchmaking(), lobby, i)));
	return players;
}

std::string getAddress() { return "steam://" + getHost().id; }

std::string getValue(const std::string &key)
{
	const steam::Api &api = getJoinedApi();
	return api.getLobbyData(api.getMatchmaking(), lobby, key.c_str());
}

void setValue(const std::string &key, const std::string &value)
{
	const steam::Api &api = getJoinedApi();
	checkValue(key, value);
	if (!isHost())
		throw love::Exception("Only the host can change the values of a session.");
	if (!api.setLobbyData(api.getMatchmaking(), lobby, key.c_str(), value.c_str()))
		throw love::Exception("Could not change the value of the session.");
}

void setOpen(bool open)
{
	const steam::Api &api = getJoinedApi();
	if (!isHost())
		throw love::Exception("Only the host can open or close a session.");
	if (!api.setLobbyJoinable(api.getMatchmaking(), lobby, open))
		throw love::Exception("Could not open or close the session.");
}

void invite(const std::string &playerId)
{
	const steam::Api &api = getJoinedApi();
	if (!api.inviteToLobby(api.getMatchmaking(), lobby, parseId(playerId)))
		throw love::Exception("Could not send the invitation.");
}

void openInviteDialog()
{
	const steam::Api &api = getJoinedApi();
	api.openInviteDialog(api.getFriends(), lobby);
}

std::vector<Friend> getFriends()
{
	const steam::Api &api = steam::getStartedApi();
	std::vector<Friend> friends;
	int count = api.getFriendCount(api.getFriends(), steam::FRIEND_FLAG_IMMEDIATE);
	for (int i = 0; i < count; i++)
	{
		uint64_t id = api.getFriend(api.getFriends(), i, steam::FRIEND_FLAG_IMMEDIATE);
		friends.push_back({getPlayer(id), api.getFriendState(api.getFriends(), id) != steam::PERSONA_OFFLINE});
	}
	return friends;
}

std::optional<std::string> findInvitation(const std::vector<std::string> &args)
{
	auto it = std::find(args.begin(), args.end(), "+connect_lobby");
	if (it == args.end() || ++it == args.end())
		return {};
	return *it;
}

}
}
