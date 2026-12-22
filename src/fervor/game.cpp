#include "internal.h"

#include "fervor/game.h"
#include "fervor/timer.h"

#include <algorithm>

namespace fervor
{

Game::~Game()
{
}

void Game::conf(Config &) {}
void Game::load(const std::vector<std::string> &) {}
void Game::update(double) {}
void Game::draw() {}
bool Game::quit() { return false; }
void Game::keyPressed(keyboard::Key, keyboard::Scancode, bool) {}
void Game::keyReleased(keyboard::Key, keyboard::Scancode) {}
void Game::textInput(const std::string &) {}
void Game::textEdited(const std::string &, int, int) {}
void Game::mouseMoved(float, float, float, float, bool) {}
void Game::mousePressed(float, float, mouse::Button, bool, int) {}
void Game::mouseReleased(float, float, mouse::Button, bool, int) {}
void Game::wheelMoved(float, float) {}
void Game::touchPressed(const touch::Touch &) {}
void Game::touchReleased(const touch::Touch &) {}
void Game::touchMoved(const touch::Touch &) {}
void Game::joystickPressed(const joystick::Joystick &, int) {}
void Game::joystickReleased(const joystick::Joystick &, int) {}
void Game::joystickAxis(const joystick::Joystick &, int, float) {}
void Game::joystickHat(const joystick::Joystick &, int, joystick::Hat) {}
void Game::gamepadPressed(const joystick::Joystick &, joystick::GamepadButton) {}
void Game::gamepadReleased(const joystick::Joystick &, joystick::GamepadButton) {}
void Game::gamepadAxis(const joystick::Joystick &, joystick::GamepadAxis, float) {}
void Game::joystickAdded(const joystick::Joystick &) {}
void Game::joystickRemoved(const joystick::Joystick &) {}
void Game::joystickSensorUpdated(const joystick::Joystick &, sensor::SensorType, Vec3) {}
void Game::sensorUpdated(sensor::SensorType, Vec3) {}
void Game::focus(bool) {}
void Game::mouseFocus(bool) {}
void Game::visible(bool) {}
void Game::exposed() {}
void Game::occluded() {}
void Game::resize(int, int) {}
void Game::fileDropped(filesystem::File, float, float) {}
void Game::directoryDropped(const std::string &, float, float) {}
void Game::dropBegan() {}
void Game::dropMoved(float, float) {}
void Game::dropCompleted(float, float) {}
void Game::displayRotated(int, window::DisplayOrientation) {}
void Game::lowMemory() {}
void Game::localeChanged() {}
void Game::themeChanged() {}
void Game::customEvent(const std::string &, const std::any &) {}

void Game::audioDisconnected(const std::vector<audio::Source> &)
{
	try
	{
		audio::setPlaybackDevice();
	}
	catch (const Exception &)
	{
		// There may be no other device.
	}
}

void Game::threadError(const thread::Thread &, const std::string &error)
{
	throw love::Exception("Thread error\n\n%s", error.c_str());
}

namespace
{

struct EventHandler
{
	Game &game;

	void operator()(const event::KeyPressed &e) { game.keyPressed(e.key, e.scancode, e.isRepeat); }
	void operator()(const event::KeyReleased &e) { game.keyReleased(e.key, e.scancode); }
	void operator()(const event::TextInput &e) { game.textInput(e.text); }
	void operator()(const event::TextEdited &e) { game.textEdited(e.text, e.start, e.length); }
	void operator()(const event::MouseMoved &e) { game.mouseMoved(e.x, e.y, e.dx, e.dy, e.isTouch); }
	void operator()(const event::MousePressed &e) { game.mousePressed(e.x, e.y, e.button, e.isTouch, e.presses); }
	void operator()(const event::MouseReleased &e) { game.mouseReleased(e.x, e.y, e.button, e.isTouch, e.presses); }
	void operator()(const event::WheelMoved &e) { game.wheelMoved(e.x, e.y); }
	void operator()(const event::TouchPressed &e) { game.touchPressed(e.touch); }
	void operator()(const event::TouchReleased &e) { game.touchReleased(e.touch); }
	void operator()(const event::TouchMoved &e) { game.touchMoved(e.touch); }
	void operator()(const event::JoystickPressed &e) { game.joystickPressed(e.joystick, e.button); }
	void operator()(const event::JoystickReleased &e) { game.joystickReleased(e.joystick, e.button); }
	void operator()(const event::JoystickAxisMoved &e) { game.joystickAxis(e.joystick, e.axis, e.value); }
	void operator()(const event::JoystickHatMoved &e) { game.joystickHat(e.joystick, e.hat, e.direction); }
	void operator()(const event::GamepadPressed &e) { game.gamepadPressed(e.joystick, e.button); }
	void operator()(const event::GamepadReleased &e) { game.gamepadReleased(e.joystick, e.button); }
	void operator()(const event::GamepadAxisMoved &e) { game.gamepadAxis(e.joystick, e.axis, e.value); }
	void operator()(const event::JoystickAdded &e) { game.joystickAdded(e.joystick); }
	void operator()(const event::JoystickRemoved &e) { game.joystickRemoved(e.joystick); }
	void operator()(const event::JoystickSensorUpdated &e) { game.joystickSensorUpdated(e.joystick, e.sensor, e.value); }
	void operator()(const event::SensorUpdated &e) { game.sensorUpdated(e.sensor, e.value); }
	void operator()(const event::Focus &e) { game.focus(e.focus); }
	void operator()(const event::MouseFocus &e) { game.mouseFocus(e.focus); }
	void operator()(const event::Visible &e) { game.visible(e.visible); }
	void operator()(const event::Exposed &) { game.exposed(); }
	void operator()(const event::Occluded &) { game.occluded(); }
	void operator()(const event::Resize &e) { game.resize(e.width, e.height); }
	void operator()(const event::FileDropped &e) { game.fileDropped(e.file, e.x, e.y); }
	void operator()(const event::DirectoryDropped &e) { game.directoryDropped(e.path, e.x, e.y); }
	void operator()(const event::DropBegan &) { game.dropBegan(); }
	void operator()(const event::DropMoved &e) { game.dropMoved(e.x, e.y); }
	void operator()(const event::DropCompleted &e) { game.dropCompleted(e.x, e.y); }
	void operator()(const event::DisplayRotated &e) { game.displayRotated(e.display, e.orientation); }
	void operator()(const event::ThreadError &e) { game.threadError(e.thread, e.error); }
	void operator()(const event::LowMemory &) { game.lowMemory(); }
	void operator()(const event::LocaleChanged &) { game.localeChanged(); }
	void operator()(const event::ThemeChanged &) { game.themeChanged(); }
	void operator()(const event::AudioDisconnected &e) { game.audioDisconnected(e.sources); }
	// The main loop deals with this event.
	void operator()(const event::Quit &) {}
	void operator()(const event::Custom &e) { game.customEvent(e.name, e.value); }
};

}

void Game::handleEvent(const event::Event &event)
{
	std::visit(EventHandler{*this}, event);
}

std::optional<event::Quit> Game::frame()
{
	event::pump();
	while (std::optional<event::Event> event = event::poll())
	{
		if (auto e = std::get_if<event::Quit>(&*event))
		{
			if (e->force || !quit())
				return *e;
		}
		else
			handleEvent(*event);
	}

	double dt = timer::step();
	if (timer::getTickRate() > 0)
	{
		timer::addTickTime(dt);
		while (timer::startTick())
			update(1 / timer::getTickRate());
	}
	else
		update(dt);

	if (love::Module::getInstance<love::Module>(love::Module::M_GRAPHICS) && graphics::isActive())
	{
		graphics::origin();
		graphics::clear(graphics::getBackgroundColor());
		draw();
		graphics::present();
	}
#ifndef __EMSCRIPTEN__
	else if (timer::getTickRate() > 0)
	{
		// This wakes up regularly so that events do not have to wait for a slow tick.
		timer::sleep(std::min(std::max(timer::getTimeUntilTick(), 0.0), 0.05));
		return {};
	}

	timer::sleep(0.001);
#endif
	return {};
}

}
