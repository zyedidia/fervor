#pragma once

#include "core.h"

namespace fervor
{
namespace sensor
{

enum class SensorType
{
	Accelerometer, Gyroscope,
};
FERVOR_ENUM(SensorType);

FERVOR_API bool hasSensor(SensorType type);
FERVOR_API bool isEnabled(SensorType type);
FERVOR_API void setEnabled(SensorType type, bool enable);
FERVOR_API Vec3 getData(SensorType type);
FERVOR_API std::string getName(SensorType type);

}
}
