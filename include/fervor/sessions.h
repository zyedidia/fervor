#pragma once

#include "core.h"

#include <map>
#include <optional>
#include <variant>

namespace fervor
{
// Lets players find and invite each other. A session is a group of players with
// a host. It does not send messages, but has the address of the host for
// network::connect.
//
// Sessions use the lobbies of Steam, so steam::start has to be called first. All
// functions except isSupported, poll and findInvitation throw otherwise. They can
// only be used in the main thread.
//
// Functions return the current state, which can be newer than the next event.
namespace sessions
{

enum class Visibility
{
	// Players need an invitation.
	Private,
	// Friends of the players can also join from their list of friends.
	Friends,
	// Everyone can find the session with list.
	Public,
};

// How far away the sessions in a list can be. The closest ones come first.
enum class Distance
{
	Region, Far, Worldwide,
};

struct Player
{
	std::string id;
	// Can be empty or a placeholder until PlayerChanged is sent.
	std::string name;
};

struct Friend : Player
{
	bool online = false;
};

using Values = std::map<std::string, std::string>;

struct SessionSettings
{
	Visibility visibility = Visibility::Public;
	// Includes the host. Steam allows up to 250.
	int maxPlayers = 4;
	// Everyone who finds the session can see these.
	Values values;
};

// The values come from other players, so they can have any contents.
struct SessionInfo
{
	std::string id;
	int players = 0;
	int maxPlayers = 0;
	Values values;
};

// Sent after create and join.
struct Joined
{
	std::string id;
};

// Sent if create or join failed.
struct JoinFailed
{
	std::string message;
};

struct Listed
{
	std::vector<SessionInfo> sessions;
};

struct ListFailed
{
	std::string message;
};

// The player accepted an invitation or chose to join a friend. The game decides
// whether to call join.
struct Invited
{
	std::string id;
};

struct PlayerJoined
{
	Player player;
};

struct PlayerLeft
{
	Player player;
};

// The name of a player became known or changed.
struct PlayerChanged
{
	Player player;
};

// Another player became the host, because the previous one left. Their server may
// not be listening yet, so games that continue should use a value to tell when it
// is.
struct HostChanged
{
	Player host;
};

// Also sent to the host after changing a value.
struct ValuesChanged {};

// The connection to the session was lost, so there is none anymore. Connections of
// network stay open. Not sent after calling leave. This can arrive without Joined
// if the session is lost right after joining.
struct Left {};

using Event = std::variant<Joined, JoinFailed, Listed, ListFailed, Invited,
	PlayerJoined, PlayerLeft, PlayerChanged, HostChanged, ValuesChanged, Left>;

// Returns whether the other functions can be used.
FERVOR_API bool isSupported();
// Returns the next event, if there is one.
FERVOR_API std::optional<Event> poll();

// Create and join leave the current session first, since there can only be one.
// They replace an earlier call that has no result yet. Joining the current session
// again keeps it.
FERVOR_API void create(const SessionSettings &settings = {});
FERVOR_API void join(const std::string &id);
FERVOR_API void leave();
FERVOR_API bool isJoined();
// Searches for public sessions with free places that have all of the values. This
// replaces an earlier search that has no result yet.
FERVOR_API void list(const Values &values = {}, Distance distance = Distance::Region);

// The functions below throw without a session, unless they say otherwise.

FERVOR_API std::string getId();
FERVOR_API bool isHost();
FERVOR_API Player getHost();
FERVOR_API std::vector<Player> getPlayers();
// Returns the address for network::connect. The server of the host has to listen
// at steam://
FERVOR_API std::string getAddress();

// Returns an empty string if there is no such value.
FERVOR_API std::string getValue(const std::string &key);
// Only the host can do this. An empty value removes it.
FERVOR_API void setValue(const std::string &key, const std::string &value);
// Sets whether others can join. Only the host can do this.
FERVOR_API void setOpen(bool open);

FERVOR_API void invite(const std::string &playerId);
// Lets the player choose friends to invite, if steam::isOverlayEnabled.
FERVOR_API void openInviteDialog();

// This does not need a session.
FERVOR_API std::vector<Friend> getFriends();

// Returns the session to join if the program was started by an invitation. This
// does not need a session or Steam.
FERVOR_API std::optional<std::string> findInvitation(const std::vector<std::string> &args);

}
}
