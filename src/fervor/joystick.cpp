#include "internal.h"

#include "fervor/joystick.h"
#include "input.h"

#include "joystick/Joystick.h"
#include "joystick/JoystickModule.h"

namespace fervor
{
namespace joystick
{

using LoveJoystick = love::joystick::Joystick;
using LoveSensorType = love::sensor::Sensor::SensorType;

static love::joystick::JoystickModule *instance()
{
	return getModule<love::joystick::JoystickModule>(love::Module::M_JOYSTICK, "joystick");
}

static LoveJoystick *stick(const Joystick &joystick)
{
	return get<LoveJoystick>(joystick);
}

static LoveJoystick::GamepadInput toLove(GamepadAxis axis)
{
	LoveJoystick::GamepadInput input;
	input.type = LoveJoystick::INPUT_TYPE_AXIS;
	input.axis = convert<LoveJoystick::GamepadAxis>(axis);
	return input;
}

static LoveJoystick::GamepadInput toLove(GamepadButton button)
{
	LoveJoystick::GamepadInput input;
	input.type = LoveJoystick::INPUT_TYPE_BUTTON;
	input.button = convert<LoveJoystick::GamepadButton>(button);
	return input;
}

static LoveJoystick::JoystickInput toLove(const JoystickInput &input)
{
	LoveJoystick::JoystickInput result = {};
	result.type = convert<LoveJoystick::InputType>(input.type);
	switch (input.type)
	{
	case InputType::Axis:
		result.axis = input.index;
		break;
	case InputType::Button:
		result.button = input.index;
		break;
	case InputType::Hat:
		result.hat.index = input.index;
		result.hat.value = convert<LoveJoystick::Hat>(input.hat);
		break;
	}
	return result;
}

static std::optional<JoystickInput> getMapping(const Joystick &joystick, const LoveJoystick::GamepadInput &gamepadInput)
{
	LoveJoystick::JoystickInput input = stick(joystick)->getGamepadMapping(gamepadInput);
	switch (input.type)
	{
	case LoveJoystick::INPUT_TYPE_AXIS:
		return JoystickInput{InputType::Axis, input.axis, Hat::Centered};
	case LoveJoystick::INPUT_TYPE_BUTTON:
		return JoystickInput{InputType::Button, input.button, Hat::Centered};
	case LoveJoystick::INPUT_TYPE_HAT:
		return JoystickInput{InputType::Hat, input.hat.index, convert<Hat>(input.hat.value)};
	default:
		return {};
	}
}

bool Joystick::isConnected() const { return stick(*this)->isConnected(); }
std::string Joystick::getName() const { return stick(*this)->getName(); }
int Joystick::getID() const { return stick(*this)->getID(); }

std::optional<int> Joystick::getInstanceID() const
{
	int id = stick(*this)->getInstanceID();
	if (id < 0)
		return {};
	return id;
}

std::string Joystick::getGUID() const { return stick(*this)->getGUID(); }

DeviceInfo Joystick::getDeviceInfo() const
{
	DeviceInfo info;
	stick(*this)->getDeviceInfo(info.vendorId, info.productId, info.productVersion);
	return info;
}

JoystickType Joystick::getJoystickType() const { return convert<JoystickType>(stick(*this)->getJoystickType()); }
int Joystick::getAxisCount() const { return stick(*this)->getAxisCount(); }
int Joystick::getButtonCount() const { return stick(*this)->getButtonCount(); }
int Joystick::getHatCount() const { return stick(*this)->getHatCount(); }
float Joystick::getAxis(int axis) const { return stick(*this)->getAxis(axis); }
std::vector<float> Joystick::getAxes() const { return stick(*this)->getAxes(); }

Hat Joystick::getHat(int hat) const
{
	auto value = stick(*this)->getHat(hat);
	return value == LoveJoystick::HAT_INVALID ? Hat::Centered : convert<Hat>(value);
}

bool Joystick::isDown(const std::vector<int> &buttons) const { return stick(*this)->isDown(buttons); }
void Joystick::setPlayerIndex(int index) { stick(*this)->setPlayerIndex(index); }
int Joystick::getPlayerIndex() const { return stick(*this)->getPlayerIndex(); }
bool Joystick::isGamepad() const { return stick(*this)->isGamepad(); }
GamepadType Joystick::getGamepadType() const { return convert<GamepadType>(stick(*this)->getGamepadType()); }
float Joystick::getGamepadAxis(GamepadAxis axis) const { return stick(*this)->getGamepadAxis(convert<LoveJoystick::GamepadAxis>(axis)); }
bool Joystick::isGamepadDown(const std::vector<GamepadButton> &buttons) const { return stick(*this)->isGamepadDown(convertAll<LoveJoystick::GamepadButton>(buttons)); }
std::optional<JoystickInput> Joystick::getGamepadMapping(GamepadAxis axis) const { return getMapping(*this, toLove(axis)); }
std::optional<JoystickInput> Joystick::getGamepadMapping(GamepadButton button) const { return getMapping(*this, toLove(button)); }
std::string Joystick::getGamepadMappingString() const { return stick(*this)->getGamepadMappingString(); }

bool Joystick::isVibrationSupported() const { return stick(*this)->isVibrationSupported(); }
bool Joystick::setVibration(float left, float right, float duration) { return stick(*this)->setVibration(left, right, duration); }
bool Joystick::setVibration() { return stick(*this)->setVibration(); }

Vibration Joystick::getVibration() const
{
	Vibration vibration;
	stick(*this)->getVibration(vibration.left, vibration.right);
	return vibration;
}

bool Joystick::hasSensor(sensor::SensorType type) const { return stick(*this)->hasSensor(convert<LoveSensorType>(type)); }
bool Joystick::isSensorEnabled(sensor::SensorType type) const { return stick(*this)->isSensorEnabled(convert<LoveSensorType>(type)); }
void Joystick::setSensorEnabled(sensor::SensorType type, bool enable) { stick(*this)->setSensorEnabled(convert<LoveSensorType>(type), enable); }
Vec3 Joystick::getSensorData(sensor::SensorType type) const { return toVec3(stick(*this)->getSensorData(convert<LoveSensorType>(type))); }

DevicePowerInfo Joystick::getPowerInfo() const
{
	int percent = -1;
	DevicePowerInfo info;
	info.type = convert<PowerType>(stick(*this)->getPowerInfo(percent));
	if (percent >= 0)
		info.percent = percent;
	return info;
}

ConnectionType Joystick::getConnectionState() const { return convert<ConnectionType>(stick(*this)->getConnectionState()); }

std::vector<Joystick> getJoysticks()
{
	std::vector<Joystick> joysticks;
	for (int i = 0; i < getJoystickCount(); i++)
		joysticks.push_back(wrap<Joystick>(instance()->getJoystick(i)));
	return joysticks;
}

int getJoystickCount() { return instance()->getJoystickCount(); }

std::optional<int> getIndex(const Joystick &joystick)
{
	int index = instance()->getIndex(stick(joystick));
	if (index < 0)
		return {};
	return index;
}

void setBackgroundEvents(bool enable) { instance()->setBackgroundEvents(enable); }
bool hasBackgroundEvents() { return instance()->hasBackgroundEvents(); }

bool setGamepadMapping(const std::string &guid, GamepadAxis axis, const JoystickInput &input)
{
	return instance()->setGamepadMapping(guid, toLove(axis), toLove(input));
}

bool setGamepadMapping(const std::string &guid, GamepadButton button, const JoystickInput &input)
{
	return instance()->setGamepadMapping(guid, toLove(button), toLove(input));
}

void loadGamepadMappings(const std::string &mappings)
{
	auto info = filesystem::getInfo(mappings);
	bool isFile = info && info->type == filesystem::FileType::File;
	instance()->loadGamepadMappings(isFile ? filesystem::read(mappings) : mappings);
}

std::string saveGamepadMappings() { return instance()->saveGamepadMappings(); }
std::string getGamepadMappingString(const std::string &guid) { return instance()->getGamepadMappingString(guid); }

}
}
