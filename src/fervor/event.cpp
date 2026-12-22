#include "internal.h"

#include "fervor/event.h"
#include "input.h"

#include "event/Event.h"
#include "filesystem/File.h"
#include "joystick/Joystick.h"

#include <cstring>
#include <map>

namespace fervor
{
namespace event
{

using love::Variant;
using love::event::Message;

// Holds an event that was pushed by the game.
class EventObject : public love::Object
{
public:
	static love::Type type;

	EventObject(const Event &event) : event(event) {}

	const Event event;
};

love::Type EventObject::type("EventObject", &love::Object::type);

static const char *PUSHED_EVENT = "fervor";

// Reads the arguments of LOVE's messages.
class Arguments
{
public:
	Arguments(const Message &message) : args(message.args) {}

	bool has(size_t i) const
	{
		return i < args.size() && args[i].getType() != Variant::NIL;
	}

	double number(size_t i) const
	{
		return has(i) && args[i].getType() == Variant::NUMBER ? args[i].getData().number : 0.0;
	}

	float real(size_t i) const { return (float) number(i); }
	int integer(size_t i) const { return (int) number(i); }

	bool boolean(size_t i) const
	{
		return has(i) && args[i].getType() == Variant::BOOLEAN && args[i].getData().boolean;
	}

	std::string string(size_t i) const
	{
		if (!has(i))
			return "";
		const Variant::Data &data = args[i].getData();
		if (args[i].getType() == Variant::STRING)
			return std::string(data.string->str, data.string->len);
		if (args[i].getType() == Variant::SMALLSTRING)
			return std::string(data.smallstring.str, data.smallstring.len);
		return "";
	}

	template <typename E>
	E constant(size_t i, E fallback) const
	{
		fromString(string(i), fallback);
		return fallback;
	}

	love::Object *object(size_t i) const
	{
		return has(i) && args[i].getType() == Variant::LOVEOBJECT ? args[i].getData().objectproxy.object : nullptr;
	}

	keyboard::Key key(size_t i) const { return constant(i, keyboard::Key::Unknown); }
	keyboard::Scancode scancode(size_t i) const { return constant(i, keyboard::Scancode::Unknown); }
	sensor::SensorType sensor(size_t i) const { return constant(i, sensor::SensorType::Accelerometer); }
	Vec3 vector(size_t i) const { return {real(i), real(i + 1), real(i + 2)}; }
	joystick::Joystick joystick() const { return wrap<joystick::Joystick>(object(0)); }

	std::vector<audio::Source> sources() const
	{
		std::vector<audio::Source> sources;
		if (has(0) && args[0].getType() == Variant::TABLE)
		{
			for (const auto &pair : args[0].getData().table->pairs)
				sources.push_back(wrap<audio::Source>(pair.second.getData().objectproxy.object));
		}
		return sources;
	}

	touch::Touch touch() const
	{
		touch::Touch touch;
		touch.id = has(0) ? (int64_t) (intptr_t) args[0].getData().userdata : 0;
		touch.position = {real(1), real(2)};
		touch.delta = {real(3), real(4)};
		touch.pressure = real(5);
		touch.deviceType = constant(6, touch::DeviceType::Touchscreen);
		touch.isMouse = boolean(7);
		return touch;
	}

private:
	const std::vector<Variant> &args;
};

using Decoder = Event (*)(const Arguments &a);

// Indices in LOVE's messages start at 1.
static const std::map<std::string, Decoder> decoders =
{
	{"keypressed", [](const Arguments &a) -> Event { return KeyPressed{a.key(0), a.scancode(1), a.boolean(2)}; }},
	{"keyreleased", [](const Arguments &a) -> Event { return KeyReleased{a.key(0), a.scancode(1)}; }},
	{"textinput", [](const Arguments &a) -> Event { return TextInput{a.string(0)}; }},
	{"textedited", [](const Arguments &a) -> Event { return TextEdited{a.string(0), a.integer(1), a.integer(2)}; }},
	{"mousemoved", [](const Arguments &a) -> Event { return MouseMoved{a.real(0), a.real(1), a.real(2), a.real(3), a.boolean(4)}; }},
	{"mousepressed", [](const Arguments &a) -> Event { return MousePressed{a.real(0), a.real(1), fromLoveButton(a.integer(2)), a.boolean(3), a.integer(4)}; }},
	{"mousereleased", [](const Arguments &a) -> Event { return MouseReleased{a.real(0), a.real(1), fromLoveButton(a.integer(2)), a.boolean(3), a.integer(4)}; }},
	{"wheelmoved", [](const Arguments &a) -> Event { return WheelMoved{a.real(0), a.real(1), a.string(2) == "flipped"}; }},
	{"touchpressed", [](const Arguments &a) -> Event { return TouchPressed{a.touch()}; }},
	{"touchreleased", [](const Arguments &a) -> Event { return TouchReleased{a.touch()}; }},
	{"touchmoved", [](const Arguments &a) -> Event { return TouchMoved{a.touch()}; }},
	{"joystickpressed", [](const Arguments &a) -> Event { return JoystickPressed{a.joystick(), a.integer(1) - 1}; }},
	{"joystickreleased", [](const Arguments &a) -> Event { return JoystickReleased{a.joystick(), a.integer(1) - 1}; }},
	{"joystickaxis", [](const Arguments &a) -> Event { return JoystickAxisMoved{a.joystick(), a.integer(1) - 1, a.real(2)}; }},
	{"joystickhat", [](const Arguments &a) -> Event { return JoystickHatMoved{a.joystick(), a.integer(1) - 1, a.constant(2, joystick::Hat::Centered)}; }},
	{"gamepadpressed", [](const Arguments &a) -> Event { return GamepadPressed{a.joystick(), a.constant(1, joystick::GamepadButton::A)}; }},
	{"gamepadreleased", [](const Arguments &a) -> Event { return GamepadReleased{a.joystick(), a.constant(1, joystick::GamepadButton::A)}; }},
	{"gamepadaxis", [](const Arguments &a) -> Event { return GamepadAxisMoved{a.joystick(), a.constant(1, joystick::GamepadAxis::LeftX), a.real(2)}; }},
	{"joystickadded", [](const Arguments &a) -> Event { return JoystickAdded{a.joystick()}; }},
	{"joystickremoved", [](const Arguments &a) -> Event { return JoystickRemoved{a.joystick()}; }},
	{"joysticksensorupdated", [](const Arguments &a) -> Event { return JoystickSensorUpdated{a.joystick(), a.sensor(1), a.vector(2)}; }},
	{"sensorupdated", [](const Arguments &a) -> Event { return SensorUpdated{a.sensor(0), a.vector(1)}; }},
	{"focus", [](const Arguments &a) -> Event { return Focus{a.boolean(0)}; }},
	{"mousefocus", [](const Arguments &a) -> Event { return MouseFocus{a.boolean(0)}; }},
	{"visible", [](const Arguments &a) -> Event { return Visible{a.boolean(0)}; }},
	{"exposed", [](const Arguments &) -> Event { return Exposed{}; }},
	{"occluded", [](const Arguments &) -> Event { return Occluded{}; }},
	{"resize", [](const Arguments &a) -> Event { return Resize{a.integer(0), a.integer(1)}; }},
	{"filedropped", [](const Arguments &a) -> Event { return FileDropped{wrap<filesystem::File>(a.object(0)), a.real(1), a.real(2)}; }},
	{"directorydropped", [](const Arguments &a) -> Event { return DirectoryDropped{a.string(0), a.real(1), a.real(2)}; }},
	{"dropbegan", [](const Arguments &) -> Event { return DropBegan{}; }},
	{"dropmoved", [](const Arguments &a) -> Event { return DropMoved{a.real(0), a.real(1)}; }},
	{"dropcompleted", [](const Arguments &a) -> Event { return DropCompleted{a.real(0), a.real(1)}; }},
	{"displayrotated", [](const Arguments &a) -> Event { return DisplayRotated{a.integer(0) - 1, a.constant(1, window::DisplayOrientation::Unknown)}; }},
	{"lowmemory", [](const Arguments &) -> Event { return LowMemory{}; }},
	{"localechanged", [](const Arguments &) -> Event { return LocaleChanged{}; }},
	{"themechanged", [](const Arguments &) -> Event { return ThemeChanged{}; }},
	{"audiodisconnected", [](const Arguments &a) -> Event { return AudioDisconnected{a.sources()}; }},
	{"quit", [](const Arguments &a) -> Event { return Quit{a.integer(0), a.string(0) == "restart", a.boolean(2)}; }},
	{PUSHED_EVENT, [](const Arguments &a) -> Event { return static_cast<EventObject *>(a.object(0))->event; }},
};

static love::event::Event *instance()
{
	return getModule<love::event::Event>(love::Module::M_EVENT, "event");
}

void pump(double timeout)
{
	instance()->pump((float) timeout);
}

std::optional<Event> poll()
{
	Message *message = nullptr;
	while (instance()->poll(message))
	{
		love::StrongRef<Message> ref(message, love::Acquire::NORETAIN);
		auto it = decoders.find(message->name);
		if (it != decoders.end())
			return it->second(Arguments(*message));
	}
	return {};
}

void push(const Event &event)
{
	love::StrongRef<EventObject> object(new EventObject(event), love::Acquire::NORETAIN);
	std::vector<Variant> args = {Variant(&EventObject::type, object)};
	love::StrongRef<Message> message(new Message(PUSHED_EVENT, args), love::Acquire::NORETAIN);
	instance()->push(message);
}

void clear() { instance()->clear(); }
void quit(int exitCode) { push(Quit{exitCode, false, false}); }
void restart() { push(Quit{0, true, false}); }

}
}
