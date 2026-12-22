#pragma once

#include "image.h"

namespace fervor
{
namespace mouse
{

// Additional buttons have the values that follow.
enum class Button
{
	Left, Right, Middle, X1, X2,
};

enum class SystemCursor
{
	Arrow, IBeam, Wait, Crosshair, WaitArrow, SizeNWSE, SizeNESW, SizeWE, SizeNS, SizeAll, No, Hand,
};
FERVOR_ENUM(SystemCursor);

class FERVOR_API Cursor : public Object
{
public:
	// Returns nothing for cursors that were created from an image.
	std::optional<SystemCursor> getSystemType() const;
};

FERVOR_API Cursor newCursor(const filesystem::DataSource &image, int hotX = 0, int hotY = 0);
// Uses several versions of the image for different DPI scales.
FERVOR_API Cursor newCursor(const std::vector<image::ImageData> &images, int hotX = 0, int hotY = 0);
FERVOR_API Cursor getSystemCursor(SystemCursor cursor);
// An empty cursor restores the default one.
FERVOR_API void setCursor(const Cursor &cursor = {});
FERVOR_API Cursor getCursor();
FERVOR_API bool isCursorSupported();

struct GlobalPosition
{
	Vec2 position;
	int display = 0;
};

FERVOR_API Vec2 getPosition();
FERVOR_API float getX();
FERVOR_API float getY();
FERVOR_API void setPosition(float x, float y);
FERVOR_API void setX(float x);
FERVOR_API void setY(float y);
// The position relative to the display instead of the window.
FERVOR_API GlobalPosition getGlobalPosition();

// Returns true if any of the given buttons are held down.
FERVOR_API bool isDown(const std::vector<Button> &buttons);

template <typename... Buttons>
bool isDown(Button button, Buttons... buttons)
{
	return isDown(std::vector<Button>{button, buttons...});
}

FERVOR_API void setVisible(bool visible);
FERVOR_API bool isVisible();
FERVOR_API void setGrabbed(bool grab);
FERVOR_API bool isGrabbed();
// Hides the cursor and reports relative motion without limits.
FERVOR_API bool setRelativeMode(bool enable);
FERVOR_API bool getRelativeMode();

}
}
