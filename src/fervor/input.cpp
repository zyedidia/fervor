#include "internal.h"

#include "fervor/keyboard.h"
#include "fervor/mouse.h"
#include "fervor/sensor.h"
#include "fervor/touch.h"
#include "input.h"

#include "image/ImageData.h"
#include "keyboard/Keyboard.h"
#include "mouse/Cursor.h"
#include "mouse/Mouse.h"
#include "sensor/Sensor.h"

namespace fervor
{

namespace keyboard
{

using love::keyboard::Keyboard;

static Keyboard *instance()
{
	return getModule<Keyboard>(love::Module::M_KEYBOARD, "keyboard");
}

bool isDown(const std::vector<Key> &keys) { return instance()->isDown(convertAll<Keyboard::Key>(keys)); }
bool isScancodeDown(const std::vector<Scancode> &scancodes) { return instance()->isScancodeDown(convertAll<Keyboard::Scancode>(scancodes)); }
bool isModifierActive(ModifierKey key) { return instance()->isModifierActive(convert<Keyboard::ModifierKey>(key)); }
Scancode getScancodeFromKey(Key key) { return convert<Scancode>(instance()->getScancodeFromKey(convert<Keyboard::Key>(key))); }
Key getKeyFromScancode(Scancode scancode) { return convert<Key>(instance()->getKeyFromScancode(convert<Keyboard::Scancode>(scancode))); }
void setKeyRepeat(bool enable) { instance()->setKeyRepeat(enable); }
bool hasKeyRepeat() { return instance()->hasKeyRepeat(); }
void setTextInput(bool enable) { instance()->setTextInput(enable); }
void setTextInput(bool enable, const Rect &area) { instance()->setTextInput(enable, area.x, area.y, area.width, area.height); }
bool hasTextInput() { return instance()->hasTextInput(); }
bool hasScreenKeyboard() { return instance()->hasScreenKeyboard(); }
bool isScreenKeyboardVisible() { return instance()->isScreenKeyboardVisible(); }

}

namespace mouse
{

using LoveCursor = love::mouse::Cursor;

static love::mouse::Mouse *instance()
{
	return getModule<love::mouse::Mouse>(love::Module::M_MOUSE, "mouse");
}

std::optional<SystemCursor> Cursor::getSystemType() const
{
	LoveCursor *cursor = get<LoveCursor>(*this);
	if (cursor->getType() != LoveCursor::CURSORTYPE_SYSTEM)
		return {};
	return convert<SystemCursor>(cursor->getSystemType());
}

Cursor newCursor(const filesystem::DataSource &image, int hotX, int hotY)
{
	return newCursor(std::vector<image::ImageData>{image::newImageData(image)}, hotX, hotY);
}

Cursor newCursor(const std::vector<image::ImageData> &images, int hotX, int hotY)
{
	return adopt<Cursor>(instance()->newCursor(getAll<love::image::ImageData>(images), hotX, hotY));
}

Cursor getSystemCursor(SystemCursor cursor)
{
	return wrap<Cursor>(instance()->getSystemCursor(convert<LoveCursor::SystemCursor>(cursor)));
}

void setCursor(const Cursor &cursor)
{
	if (cursor)
		instance()->setCursor(get<LoveCursor>(cursor));
	else
		instance()->setCursor();
}

Cursor getCursor() { return wrap<Cursor>(instance()->getCursor()); }
bool isCursorSupported() { return instance()->isCursorSupported(); }

Vec2 getPosition()
{
	double x = 0, y = 0;
	instance()->getPosition(x, y);
	return {(float) x, (float) y};
}

float getX() { return getPosition().x; }
float getY() { return getPosition().y; }
void setPosition(float x, float y) { instance()->setPosition(x, y); }
void setX(float x) { setPosition(x, getY()); }
void setY(float y) { setPosition(getX(), y); }

GlobalPosition getGlobalPosition()
{
	double x = 0, y = 0;
	int display = 0;
	instance()->getGlobalPosition(x, y, display);
	return {{(float) x, (float) y}, display};
}

bool isDown(const std::vector<Button> &buttons)
{
	std::vector<int> indices;
	for (Button button : buttons)
		indices.push_back(toLoveButton(button));
	return instance()->isDown(indices);
}

void setVisible(bool visible) { instance()->setVisible(visible); }
bool isVisible() { return instance()->isVisible(); }
void setGrabbed(bool grab) { instance()->setGrabbed(grab); }
bool isGrabbed() { return instance()->isGrabbed(); }
bool setRelativeMode(bool enable) { return instance()->setRelativeMode(enable); }
bool getRelativeMode() { return instance()->getRelativeMode(); }

}

namespace sensor
{

using LoveSensor = love::sensor::Sensor;

static LoveSensor *instance()
{
	return getModule<LoveSensor>(love::Module::M_SENSOR, "sensor");
}

bool hasSensor(SensorType type) { return instance()->hasSensor(convert<LoveSensor::SensorType>(type)); }
bool isEnabled(SensorType type) { return instance()->isEnabled(convert<LoveSensor::SensorType>(type)); }
void setEnabled(SensorType type, bool enable) { instance()->setEnabled(convert<LoveSensor::SensorType>(type), enable); }
Vec3 getData(SensorType type) { return toVec3(instance()->getData(convert<LoveSensor::SensorType>(type))); }
std::string getName(SensorType type) { return instance()->getSensorName(convert<LoveSensor::SensorType>(type)); }

}

namespace touch
{

static love::touch::Touch *instance()
{
	return getModule<love::touch::Touch>(love::Module::M_TOUCH, "touch");
}

std::vector<Touch> getTouches()
{
	std::vector<Touch> touches;
	for (const auto &touch : instance()->getTouches())
		touches.push_back(fromLoveTouch(touch));
	return touches;
}

std::vector<Touch> getTouches(DeviceType type)
{
	std::vector<Touch> touches;
	for (const Touch &touch : getTouches())
	{
		if (touch.deviceType == type)
			touches.push_back(touch);
	}
	return touches;
}

Touch getTouch(TouchId id)
{
	return fromLoveTouch(instance()->getTouch(id));
}

}

}
