#pragma once

#include "sensor.h"

#include <optional>

namespace fervor
{
namespace joystick
{

enum class Hat
{
	Centered = 1, Up, Right, Down, Left, RightUp, RightDown, LeftUp, LeftDown,
};
FERVOR_ENUM(Hat);

enum class JoystickType
{
	Unknown, Gamepad, Wheel, ArcadeStick, FlightStick, DancePad, Guitar, DrumKit, ArcadePad, Throttle,
};
FERVOR_ENUM(JoystickType);

enum class GamepadType
{
	Unknown, Xbox360, XboxOne, PS3, PS4, PS5, NintendoSwitchPro, AmazonLuna, Stadia,
	Virtual, NvidiaShield, JoyconLeft, JoyconRight, JoyconPair,
};
FERVOR_ENUM(GamepadType);

enum class GamepadAxis
{
	LeftX = 1, LeftY, RightX, RightY, TriggerLeft, TriggerRight,
};
FERVOR_ENUM(GamepadAxis);

enum class GamepadButton
{
	A = 1, B, X, Y, Back, Guide, Start, LeftStick, RightStick, LeftShoulder, RightShoulder,
	DpadUp, DpadDown, DpadLeft, DpadRight, Misc1, Paddle1, Paddle2, Paddle3, Paddle4, Touchpad,
};
FERVOR_ENUM(GamepadButton);

enum class InputType
{
	Axis, Button, Hat,
};
FERVOR_ENUM(InputType);

enum class PowerType
{
	Unknown, OnBattery, NoBattery, Charging, Charged,
};
FERVOR_ENUM(PowerType);

enum class ConnectionType
{
	Unknown, Wired, Wireless,
};
FERVOR_ENUM(ConnectionType);

struct JoystickInput
{
	InputType type = InputType::Button;
	int index = 0;
	// Only used for hats.
	Hat hat = Hat::Centered;
};

struct DeviceInfo
{
	int vendorId = 0;
	int productId = 0;
	int productVersion = 0;
};

struct Vibration
{
	float left = 0;
	float right = 0;
};

struct DevicePowerInfo
{
	PowerType type = PowerType::Unknown;
	std::optional<int> percent;
};

// A joystick stays the same object when it is disconnected and reconnected.
class FERVOR_API Joystick : public Object
{
public:
	bool isConnected() const;
	std::string getName() const;
	int getID() const;
	// Changes when the joystick is reconnected, and is empty while it is not
	// connected.
	std::optional<int> getInstanceID() const;
	std::string getGUID() const;
	DeviceInfo getDeviceInfo() const;
	JoystickType getJoystickType() const;

	int getAxisCount() const;
	int getButtonCount() const;
	int getHatCount() const;
	float getAxis(int axis) const;
	std::vector<float> getAxes() const;
	Hat getHat(int hat) const;
	bool isDown(int button) const { return isDown(std::vector<int>{button}); }
	bool isDown(const std::vector<int> &buttons) const;
	void setPlayerIndex(int index);
	// Returns -1 if there is no index.
	int getPlayerIndex() const;

	// Gamepads have a standard set of buttons and axes.
	bool isGamepad() const;
	GamepadType getGamepadType() const;
	float getGamepadAxis(GamepadAxis axis) const;
	bool isGamepadDown(GamepadButton button) const { return isGamepadDown(std::vector<GamepadButton>{button}); }
	bool isGamepadDown(const std::vector<GamepadButton> &buttons) const;
	std::optional<JoystickInput> getGamepadMapping(GamepadAxis axis) const;
	std::optional<JoystickInput> getGamepadMapping(GamepadButton button) const;
	std::string getGamepadMappingString() const;

	bool isVibrationSupported() const;
	// A duration of -1 vibrates until the next call.
	bool setVibration(float left, float right, float duration = -1);
	// Stops the vibration.
	bool setVibration();
	Vibration getVibration() const;

	bool hasSensor(sensor::SensorType type) const;
	bool isSensorEnabled(sensor::SensorType type) const;
	void setSensorEnabled(sensor::SensorType type, bool enable);
	Vec3 getSensorData(sensor::SensorType type) const;
	DevicePowerInfo getPowerInfo() const;
	ConnectionType getConnectionState() const;
};

FERVOR_API std::vector<Joystick> getJoysticks();
FERVOR_API int getJoystickCount();
// Returns the index in getJoysticks, or nothing for disconnected joysticks.
FERVOR_API std::optional<int> getIndex(const Joystick &joystick);
FERVOR_API void setBackgroundEvents(bool enable);
FERVOR_API bool hasBackgroundEvents();

FERVOR_API bool setGamepadMapping(const std::string &guid, GamepadAxis axis, const JoystickInput &input);
FERVOR_API bool setGamepadMapping(const std::string &guid, GamepadButton button, const JoystickInput &input);
// Accepts a filename or the mappings themselves.
FERVOR_API void loadGamepadMappings(const std::string &mappings);
FERVOR_API std::string saveGamepadMappings();
FERVOR_API std::string getGamepadMappingString(const std::string &guid);

}
}
