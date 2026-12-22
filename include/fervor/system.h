#pragma once

#include "core.h"

#include <optional>

namespace fervor
{
namespace system
{

enum class PowerState
{
	Unknown, Battery, NoBattery, Charging, Charged,
};
FERVOR_ENUM(PowerState);

struct PowerInfo
{
	PowerState state = PowerState::Unknown;
	std::optional<int> percent;
	std::optional<int> seconds;
};

// Returns "Windows", "OS X", "Linux" or "Web" on the main platforms.
FERVOR_API std::string getOS();
FERVOR_API int getProcessorCount();
// Returns the amount of memory in megabytes.
FERVOR_API int getMemorySize();
FERVOR_API void setClipboardText(const std::string &text);
FERVOR_API std::string getClipboardText();
FERVOR_API PowerInfo getPowerInfo();
FERVOR_API bool openURL(const std::string &url);
FERVOR_API void vibrate(double seconds = 0.5);
FERVOR_API bool hasBackgroundMusic();
FERVOR_API std::vector<std::string> getPreferredLocales();

}
}
