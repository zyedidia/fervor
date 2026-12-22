#pragma once

#include "core.h"

namespace fervor
{
namespace timer
{

// Measures the time since the last call. The default game loop calls this once
// per frame.
FERVOR_API double step();
FERVOR_API double getDelta();
FERVOR_API double getAverageDelta();
FERVOR_API int getFPS();
// Returns the time in seconds since an unspecified point.
FERVOR_API double getTime();
FERVOR_API void sleep(double seconds);

// See Config::tickRate.
FERVOR_API void setTickRate(double rate);
FERVOR_API double getTickRate();
// Returns how much of the time until the next tick has passed, from 0 to 1. This
// can be used to draw positions between those of the last two ticks.
FERVOR_API double getTickFraction();

}
}
