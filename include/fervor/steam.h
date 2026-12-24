#pragma once

#include "core.h"

namespace fervor
{
// Functions that are specific to Steam. They can only be used in the main
// thread, and need start to be called first unless they say otherwise.
namespace steam
{

// Returns whether the library of the Steamworks SDK is next to the engine or the
// game, and has a supported version. This does not need start.
FERVOR_API bool isSupported();
// Connects to the Steam client of the player, which makes steam:// addresses
// and sessions available. Returns false if Steam is not running or does not know
// the game. Throws if Steam is not supported.
FERVOR_API bool start();
FERVOR_API bool isStarted();
// Starts the game again through Steam if it was started in another way. Returns
// whether the program should end. This has to be called before start.
FERVOR_API bool restartIfNecessary(uint32_t appId);

FERVOR_API uint32_t getAppId();
FERVOR_API uint64_t getUserId();
FERVOR_API std::string getUserName();
// Returns the language that the player chose for the game, like "english".
FERVOR_API std::string getLanguage();
FERVOR_API bool isDLCInstalled(uint32_t appId);

// Achievements and stats have the names that the settings of the game on Steam
// give them. Unknown names throw.

FERVOR_API std::vector<std::string> getAchievements();
FERVOR_API bool isAchieved(const std::string &name);
// Unlocks an achievement and stores all changes. If Steam cannot store them now,
// it does so when the game ends.
FERVOR_API void achieve(const std::string &name);

FERVOR_API int32_t getIntStat(const std::string &name);
FERVOR_API float getFloatStat(const std::string &name);
// Changes to stats have to be stored with storeStats.
FERVOR_API void setIntStat(const std::string &name, int32_t value);
FERVOR_API void setFloatStat(const std::string &name, float value);
// Sends changes to Steam, which limits how often this is possible. Changes are
// also stored when the game ends.
FERVOR_API void storeStats();
// Resets all stats, and optionally achievements. This is meant for testing.
FERVOR_API void resetStats(bool achievements = false);

// Returns whether the overlay can be shown. This takes a few seconds after the
// game starts, and needs the game to be started by Steam.
FERVOR_API bool isOverlayEnabled();
// Returns whether the overlay is open, when most games should pause.
FERVOR_API bool isOverlayActive();
// Opens a page of the overlay, such as "friends" or "achievements".
FERVOR_API void openOverlay(const std::string &page = "");
FERVOR_API void openOverlayURL(const std::string &url);

// Sets a value that friends can see. An empty value removes it. Steam gives some
// keys a meaning, such as "status" and "steam_display".
FERVOR_API void setPresence(const std::string &key, const std::string &value);
FERVOR_API void clearPresence();

}
}
