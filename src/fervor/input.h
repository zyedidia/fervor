#pragma once

#include "fervor/mouse.h"
#include "fervor/touch.h"

#include "touch/Touch.h"

namespace fervor
{

// Mouse buttons start at 1 in LOVE.
inline int toLoveButton(mouse::Button button)
{
	return (int) button + 1;
}

inline mouse::Button fromLoveButton(int button)
{
	return (mouse::Button) (button - 1);
}

inline Vec3 toVec3(const std::vector<float> &values)
{
	Vec3 v;
	if (values.size() >= 3)
		v = {values[0], values[1], values[2]};
	return v;
}

inline touch::Touch fromLoveTouch(const love::touch::Touch::TouchInfo &info)
{
	touch::Touch touch;
	touch.id = info.id;
	touch.position = {(float) info.x, (float) info.y};
	touch.delta = {(float) info.dx, (float) info.dy};
	touch.pressure = (float) info.pressure;
	touch.deviceType = (touch::DeviceType) info.deviceType;
	touch.isMouse = info.mouse;
	return touch;
}

}
