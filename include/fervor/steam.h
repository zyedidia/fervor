#pragma once

#include "core.h"

namespace fervor
{
namespace steam
{

// Returns whether the library of the Steamworks SDK is next to the engine or the
// game, and has a supported version. start, getUserId and getUserName throw
// otherwise.
FERVOR_API bool isSupported();
// Connects to the Steam client of the player, which makes steam:// addresses
// available. Returns false if Steam is not running or does not know the game.
FERVOR_API bool start();
FERVOR_API bool isStarted();

FERVOR_API uint64_t getUserId();
FERVOR_API std::string getUserName();

}
}
