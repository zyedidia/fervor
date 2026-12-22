#pragma once

#include "core.h"

#include <optional>

namespace fervor
{
namespace touch
{

enum class DeviceType
{
	Touchscreen, Touchpad, TouchpadRelative,
};
FERVOR_ENUM(DeviceType);

using TouchId = int64_t;

struct Touch
{
	TouchId id = 0;
	Vec2 position;
	Vec2 delta;
	float pressure = 0;
	DeviceType deviceType = DeviceType::Touchscreen;
	// Whether the touch was generated from mouse input.
	bool isMouse = false;
};

FERVOR_API std::vector<Touch> getTouches();
FERVOR_API std::vector<Touch> getTouches(DeviceType type);
FERVOR_API Touch getTouch(TouchId id);

}
}
