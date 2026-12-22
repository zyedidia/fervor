#pragma once

#include "audio.h"
#include "filesystem.h"
#include "joystick.h"
#include "keyboard.h"
#include "mouse.h"
#include "thread.h"
#include "touch.h"
#include "window.h"

#include <variant>

namespace fervor
{
namespace event
{

struct KeyPressed
{
	keyboard::Key key;
	keyboard::Scancode scancode;
	bool isRepeat;
};

struct KeyReleased
{
	keyboard::Key key;
	keyboard::Scancode scancode;
};

struct TextInput
{
	std::string text;
};

struct TextEdited
{
	std::string text;
	int start;
	int length;
};

struct MouseMoved
{
	float x, y;
	float dx, dy;
	bool isTouch;
};

struct MousePressed
{
	float x, y;
	mouse::Button button;
	bool isTouch;
	int presses;
};

struct MouseReleased
{
	float x, y;
	mouse::Button button;
	bool isTouch;
	int presses;
};

struct WheelMoved
{
	float x, y;
	// Whether the system inverted the direction.
	bool flipped;
};

struct TouchPressed
{
	touch::Touch touch;
};

struct TouchReleased
{
	touch::Touch touch;
};

struct TouchMoved
{
	touch::Touch touch;
};

struct JoystickPressed
{
	joystick::Joystick joystick;
	int button;
};

struct JoystickReleased
{
	joystick::Joystick joystick;
	int button;
};

struct JoystickAxisMoved
{
	joystick::Joystick joystick;
	int axis;
	float value;
};

struct JoystickHatMoved
{
	joystick::Joystick joystick;
	int hat;
	joystick::Hat direction;
};

struct GamepadPressed
{
	joystick::Joystick joystick;
	joystick::GamepadButton button;
};

struct GamepadReleased
{
	joystick::Joystick joystick;
	joystick::GamepadButton button;
};

struct GamepadAxisMoved
{
	joystick::Joystick joystick;
	joystick::GamepadAxis axis;
	float value;
};

struct JoystickAdded
{
	joystick::Joystick joystick;
};

struct JoystickRemoved
{
	joystick::Joystick joystick;
};

struct JoystickSensorUpdated
{
	joystick::Joystick joystick;
	sensor::SensorType sensor;
	Vec3 value;
};

struct SensorUpdated
{
	sensor::SensorType sensor;
	Vec3 value;
};

struct Focus
{
	bool focus;
};

struct MouseFocus
{
	bool focus;
};

struct Visible
{
	bool visible;
};

struct Exposed {};
struct Occluded {};

struct Resize
{
	int width;
	int height;
};

struct FileDropped
{
	filesystem::File file;
	float x, y;
};

// The directory can be mounted with filesystem::mount.
struct DirectoryDropped
{
	std::string path;
	float x, y;
};

struct DropBegan {};

struct DropMoved
{
	float x, y;
};

struct DropCompleted
{
	float x, y;
};

struct DisplayRotated
{
	int display;
	window::DisplayOrientation orientation;
};

struct ThreadError
{
	thread::Thread thread;
	std::string error;
};

struct LowMemory {};
struct LocaleChanged {};
struct ThemeChanged {};

// Contains the sources that were playing on the device.
struct AudioDisconnected
{
	std::vector<audio::Source> sources;
};

struct Quit
{
	int exitCode = 0;
	// Starts the game again instead of exiting.
	bool restart = false;
	// Prevents Game::quit from canceling the event.
	bool force = false;
};

// An event with a type that is defined by the game.
struct Custom
{
	std::string name;
	std::any value;
};

using Event = std::variant<
	KeyPressed, KeyReleased, TextInput, TextEdited,
	MouseMoved, MousePressed, MouseReleased, WheelMoved,
	TouchPressed, TouchReleased, TouchMoved,
	JoystickPressed, JoystickReleased, JoystickAxisMoved, JoystickHatMoved,
	GamepadPressed, GamepadReleased, GamepadAxisMoved,
	JoystickAdded, JoystickRemoved, JoystickSensorUpdated, SensorUpdated,
	Focus, MouseFocus, Visible, Exposed, Occluded, Resize,
	FileDropped, DirectoryDropped, DropBegan, DropMoved, DropCompleted,
	DisplayRotated, ThreadError, LowMemory, LocaleChanged, ThemeChanged,
	AudioDisconnected, Quit, Custom>;

// Collects events from the system. A timeout in seconds waits for the first
// event, and a negative one waits forever.
FERVOR_API void pump(double timeout = 0);
// Returns the next event, or nothing if the queue is empty.
FERVOR_API std::optional<Event> poll();
// Adds an event to the queue. This can be called from any thread.
FERVOR_API void push(const Event &event);
FERVOR_API void clear();
FERVOR_API void quit(int exitCode = 0);
FERVOR_API void restart();

}
}
