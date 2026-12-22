#pragma once

#include "event.h"
#include "graphics.h"

#include <memory>

namespace fervor
{

// Startup settings, which Game::conf can change.
struct Config
{
	// The arguments of the program, which are set before conf is called.
	std::vector<std::string> args;

	// The name of the save directory. Defaults to the name of the executable.
	std::string identity;
	bool appendIdentity = false;
	// A directory or zip archive with the game's files. Relative paths are looked
	// up next to the executable first and then in the working directory.
	std::string assets = "assets";

	struct
	{
		// Without a window, use window::setMode to open one later.
		bool open = true;
		std::string title = "Untitled";
		std::string icon;
		int width = 800;
		int height = 600;
		window::WindowSettings settings;
	} window;

	struct
	{
		bool gammaCorrect = false;
		bool lowPower = false;
		// The renderers to try in order. The default depends on the platform.
		std::vector<graphics::Renderer> renderers;
	} graphics;

	struct
	{
		bool mixWithSystem = true;
		// Requests permission to use the microphone on systems that need it.
		bool microphone = false;
	} audio;

	// Modules that are turned off cannot be used. Turning off the window also
	// turns off graphics.
	struct
	{
		bool audio = true;
		bool graphics = true;
		bool joystick = true;
		bool physics = true;
		bool sensor = true;
		bool touch = true;
		bool video = true;
		bool window = true;
	} modules;

	// The number of times per second that Game::update is called, always with the
	// same time. If this is 0 it is called once per frame. Servers without a window
	// have no other limit, so they should set this.
	double tickRate = 0;

	bool highDPI = false;
	bool trackpadTouch = false;
	// Shows a console for games without one on Windows.
	bool console = false;
	// Shows uncaught exceptions on a screen in the window. Otherwise run throws
	// them.
	bool errorScreen = true;
};

// The base class for games. All callbacks are optional.
class FERVOR_API Game
{
public:
	Game() = default;
	Game(const Game &) = delete;
	Game &operator=(const Game &) = delete;
	virtual ~Game();

	// Called before the engine is initialized, when no other function can be
	// used yet.
	virtual void conf(Config &config);
	// Called once before the first frame.
	virtual void load(const std::vector<std::string> &args);
	virtual void update(double dt);
	virtual void draw();
	// Returns whether to cancel quitting.
	virtual bool quit();

	virtual void keyPressed(keyboard::Key key, keyboard::Scancode scancode, bool isRepeat);
	virtual void keyReleased(keyboard::Key key, keyboard::Scancode scancode);
	virtual void textInput(const std::string &text);
	virtual void textEdited(const std::string &text, int start, int length);

	virtual void mouseMoved(float x, float y, float dx, float dy, bool isTouch);
	virtual void mousePressed(float x, float y, mouse::Button button, bool isTouch, int presses);
	virtual void mouseReleased(float x, float y, mouse::Button button, bool isTouch, int presses);
	virtual void wheelMoved(float x, float y);

	virtual void touchPressed(const touch::Touch &touch);
	virtual void touchReleased(const touch::Touch &touch);
	virtual void touchMoved(const touch::Touch &touch);

	virtual void joystickPressed(const joystick::Joystick &joystick, int button);
	virtual void joystickReleased(const joystick::Joystick &joystick, int button);
	virtual void joystickAxis(const joystick::Joystick &joystick, int axis, float value);
	virtual void joystickHat(const joystick::Joystick &joystick, int hat, joystick::Hat direction);
	virtual void gamepadPressed(const joystick::Joystick &joystick, joystick::GamepadButton button);
	virtual void gamepadReleased(const joystick::Joystick &joystick, joystick::GamepadButton button);
	virtual void gamepadAxis(const joystick::Joystick &joystick, joystick::GamepadAxis axis, float value);
	virtual void joystickAdded(const joystick::Joystick &joystick);
	virtual void joystickRemoved(const joystick::Joystick &joystick);
	virtual void joystickSensorUpdated(const joystick::Joystick &joystick, sensor::SensorType sensor, Vec3 value);
	virtual void sensorUpdated(sensor::SensorType sensor, Vec3 value);

	virtual void focus(bool focus);
	virtual void mouseFocus(bool focus);
	virtual void visible(bool visible);
	virtual void exposed();
	virtual void occluded();
	virtual void resize(int width, int height);
	virtual void fileDropped(filesystem::File file, float x, float y);
	virtual void directoryDropped(const std::string &path, float x, float y);
	virtual void dropBegan();
	virtual void dropMoved(float x, float y);
	virtual void dropCompleted(float x, float y);
	virtual void displayRotated(int display, window::DisplayOrientation orientation);
	virtual void lowMemory();
	virtual void localeChanged();
	virtual void themeChanged();
	// Switches to the default audio device unless it is overridden.
	virtual void audioDisconnected(const std::vector<audio::Source> &sources);
	// Throws the error unless it is overridden.
	virtual void threadError(const thread::Thread &thread, const std::string &error);
	virtual void customEvent(const std::string &name, const std::any &value);

	// Calls the callback for an event.
	virtual void handleEvent(const event::Event &event);
	// Runs one iteration of the main loop. Returns a quit event to stop.
	// Overriding this replaces the default loop.
	virtual std::optional<event::Quit> frame();
};

// Runs a game and returns its exit code. On the web this returns immediately,
// and the game keeps running in the background.
FERVOR_API int run(const std::function<std::unique_ptr<Game>()> &newGame, int argc = 0, char **argv = nullptr);

template <typename T>
int run(int argc = 0, char **argv = nullptr)
{
	return run([]() -> std::unique_ptr<Game> { return std::make_unique<T>(); }, argc, argv);
}

}

// Defines the main function for a game class. Uncaught exceptions are printed by
// run, and make the program return 1.
#define FERVOR_MAIN(GameClass) \
	int main(int argc, char **argv) \
	{ \
		try \
		{ \
			return fervor::run<GameClass>(argc, argv); \
		} \
		catch (const std::exception &) \
		{ \
			return 1; \
		} \
	}
