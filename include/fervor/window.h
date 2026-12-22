#pragma once

#include "image.h"

namespace fervor
{
namespace window
{

enum class FullscreenType
{
	Exclusive, Desktop,
};
FERVOR_ENUM(FullscreenType);

enum class MessageBoxType
{
	Error, Warning, Info,
};
FERVOR_ENUM(MessageBoxType);

enum class FileDialogType
{
	OpenFile, OpenFolder, SaveFile,
};
FERVOR_ENUM(FileDialogType);

enum class DisplayOrientation
{
	Unknown, Landscape, LandscapeFlipped, Portrait, PortraitFlipped,
};
FERVOR_ENUM(DisplayOrientation);

enum class SystemTheme
{
	Unknown, Light, Dark,
};
FERVOR_ENUM(SystemTheme);

struct WindowSettings
{
	bool fullscreen = false;
	FullscreenType fullscreenType = FullscreenType::Desktop;
	// 1 enables vsync, 0 disables it, and -1 uses adaptive vsync.
	int vsync = 1;
	int msaa = 0;
	bool stencil = true;
	bool depth = false;
	bool resizable = false;
	int minWidth = 1;
	int minHeight = 1;
	bool borderless = false;
	bool centered = true;
	int display = 0;
	bool useDPIScale = true;
	// The position overrides whether the window is centered.
	std::optional<int> x;
	std::optional<int> y;
	// Only set by getMode.
	double refreshRate = 0;
};

struct Mode
{
	int width = 0;
	int height = 0;
	WindowSettings settings;
};

struct DisplayMode
{
	int width = 0;
	int height = 0;
	double refreshRate = 0;
};

struct Position
{
	int x = 0;
	int y = 0;
	int display = 0;
};

struct MessageBoxButtons
{
	std::vector<std::string> buttons;
	// The indices of the buttons for the enter and escape keys. The defaults are
	// the first and the last button.
	std::optional<int> enter;
	std::optional<int> escape;
};

struct FileDialogFilter
{
	std::string name;
	// Extensions separated by semicolons, or "*" for all files.
	std::string pattern;
};

struct FileDialogSettings
{
	std::string title;
	std::string acceptLabel;
	std::string cancelLabel;
	std::string defaultName;
	std::vector<FileDialogFilter> filters;
	bool multiSelect = false;
	bool attachToWindow = false;
};

struct FileDialogResult
{
	// Empty if the dialog was canceled.
	std::vector<std::string> files;
	std::optional<std::string> filter;
	std::optional<std::string> error;
};

// Recreates the window, which clears canvases.
FERVOR_API bool setMode(int width, int height, const WindowSettings &settings = {});
FERVOR_API Mode getMode();
FERVOR_API bool isOpen();

FERVOR_API int getDisplayCount();
FERVOR_API std::string getDisplayName(int display);
// The default for functions with an optional display is the window's.
FERVOR_API DisplayOrientation getDisplayOrientation(std::optional<int> display = {});
FERVOR_API std::vector<DisplayMode> getFullscreenModes(std::optional<int> display = {});
FERVOR_API Size getDesktopDimensions(std::optional<int> display = {});

FERVOR_API bool setFullscreen(bool fullscreen);
FERVOR_API bool setFullscreen(bool fullscreen, FullscreenType type);
FERVOR_API bool getFullscreen();
FERVOR_API void setPosition(int x, int y, std::optional<int> display = {});
FERVOR_API Position getPosition();
FERVOR_API Rect getSafeArea();

FERVOR_API bool setIcon(const image::ImageData &icon);
FERVOR_API image::ImageData getIcon();
FERVOR_API void setTitle(const std::string &title);
FERVOR_API std::string getTitle();
FERVOR_API void setVSync(int vsync);
FERVOR_API int getVSync();
FERVOR_API void setDisplaySleepEnabled(bool enable);
FERVOR_API bool isDisplaySleepEnabled();

FERVOR_API bool hasFocus();
FERVOR_API bool hasMouseFocus();
FERVOR_API bool isVisible();
FERVOR_API bool isOccluded();
FERVOR_API bool isMinimized();
FERVOR_API bool isMaximized();
FERVOR_API void minimize();
FERVOR_API void maximize();
FERVOR_API void restore();
FERVOR_API void focus();
FERVOR_API void requestAttention(bool continuous = false);

FERVOR_API bool isHighDPIAllowed();
FERVOR_API double getDPIScale();
FERVOR_API double getNativeDPIScale();
FERVOR_API double toPixels(double value);
FERVOR_API double fromPixels(double value);

FERVOR_API bool showMessageBox(const std::string &title, const std::string &message, MessageBoxType type = MessageBoxType::Info, bool attachToWindow = true);
// Returns the index of the pressed button, or -1 if the box was closed.
FERVOR_API int showMessageBox(const std::string &title, const std::string &message, const MessageBoxButtons &buttons, MessageBoxType type = MessageBoxType::Info, bool attachToWindow = true);
// The callback runs while events are processed.
FERVOR_API void showFileDialog(FileDialogType type, const std::function<void(const FileDialogResult &)> &callback, const FileDialogSettings &settings = {});

FERVOR_API SystemTheme getSystemTheme();
// Returns the SDL_Window pointer.
FERVOR_API void *getHandle();

}
}
