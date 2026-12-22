#include "internal.h"

#include "fervor/window.h"

#include "image/ImageData.h"
#include "window/Window.h"

#include <memory>

namespace fervor
{
namespace window
{

using LoveWindow = love::window::Window;

static LoveWindow *instance()
{
	return getModule<LoveWindow>(love::Module::M_WINDOW, "window");
}

static int displayOrCurrent(std::optional<int> display)
{
	return display ? *display : getPosition().display;
}

bool setMode(int width, int height, const WindowSettings &settings)
{
	love::window::WindowSettings s;
	s.fullscreen = settings.fullscreen;
	s.fstype = convert<LoveWindow::FullscreenType>(settings.fullscreenType);
	s.vsync = settings.vsync;
	s.msaa = settings.msaa;
	s.stencil = settings.stencil;
	s.depth = settings.depth;
	s.resizable = settings.resizable;
	s.minwidth = settings.minWidth;
	s.minheight = settings.minHeight;
	s.borderless = settings.borderless;
	s.centered = settings.centered;
	s.displayindex = settings.display;
	s.usedpiscale = settings.useDPIScale;
	s.useposition = settings.x || settings.y;
	s.x = settings.x.value_or(0);
	s.y = settings.y.value_or(0);
	return instance()->setWindow(width, height, &s);
}

Mode getMode()
{
	Mode mode;
	love::window::WindowSettings s;
	instance()->getWindow(mode.width, mode.height, s);
	mode.settings.fullscreen = s.fullscreen;
	mode.settings.fullscreenType = convert<FullscreenType>(s.fstype);
	mode.settings.vsync = s.vsync;
	mode.settings.msaa = s.msaa;
	mode.settings.stencil = s.stencil;
	mode.settings.depth = s.depth;
	mode.settings.resizable = s.resizable;
	mode.settings.minWidth = s.minwidth;
	mode.settings.minHeight = s.minheight;
	mode.settings.borderless = s.borderless;
	mode.settings.centered = s.centered;
	mode.settings.display = s.displayindex;
	mode.settings.useDPIScale = s.usedpiscale;
	mode.settings.x = s.x;
	mode.settings.y = s.y;
	mode.settings.refreshRate = s.refreshrate;
	return mode;
}

bool isOpen() { return instance()->isOpen(); }
int getDisplayCount() { return instance()->getDisplayCount(); }
std::string getDisplayName(int display) { return instance()->getDisplayName(display); }

DisplayOrientation getDisplayOrientation(std::optional<int> display)
{
	return convert<DisplayOrientation>(instance()->getDisplayOrientation(displayOrCurrent(display)));
}

std::vector<DisplayMode> getFullscreenModes(std::optional<int> display)
{
	std::vector<DisplayMode> modes;
	for (const auto &mode : instance()->getFullscreenModes(displayOrCurrent(display)))
		modes.push_back({mode.width, mode.height, mode.refreshRate});
	return modes;
}

Size getDesktopDimensions(std::optional<int> display)
{
	Size size;
	instance()->getDesktopDimensions(displayOrCurrent(display), size.width, size.height);
	return size;
}

bool setFullscreen(bool fullscreen) { return instance()->setFullscreen(fullscreen); }
bool setFullscreen(bool fullscreen, FullscreenType type) { return instance()->setFullscreen(fullscreen, convert<LoveWindow::FullscreenType>(type)); }
bool getFullscreen() { return getMode().settings.fullscreen; }

void setPosition(int x, int y, std::optional<int> display)
{
	instance()->setPosition(x, y, displayOrCurrent(display), true);
}

Position getPosition()
{
	Position position;
	instance()->getPosition(position.x, position.y, position.display);
	return position;
}

Rect getSafeArea()
{
	love::Rect area = instance()->getSafeArea();
	return {(float) area.x, (float) area.y, (float) area.w, (float) area.h};
}

bool setIcon(const image::ImageData &icon) { return instance()->setIcon(get<love::image::ImageData>(icon)); }
image::ImageData getIcon() { return wrap<image::ImageData>(instance()->getIcon()); }
void setTitle(const std::string &title) { instance()->setWindowTitle(title); }
std::string getTitle() { return instance()->getWindowTitle(); }
void setVSync(int vsync) { instance()->setVSync(vsync); }
int getVSync() { return instance()->getVSync(); }
void setDisplaySleepEnabled(bool enable) { instance()->setDisplaySleepEnabled(enable); }
bool isDisplaySleepEnabled() { return instance()->isDisplaySleepEnabled(); }
bool hasFocus() { return instance()->hasFocus(); }
bool hasMouseFocus() { return instance()->hasMouseFocus(); }
bool isVisible() { return instance()->isVisible(); }
bool isOccluded() { return instance()->isOccluded(); }
bool isMinimized() { return instance()->isMinimized(); }
bool isMaximized() { return instance()->isMaximized(); }
void minimize() { instance()->minimize(); }
void maximize() { instance()->maximize(); }
void restore() { instance()->restore(); }
void focus() { instance()->focus(); }
void requestAttention(bool continuous) { instance()->requestAttention(continuous); }
bool isHighDPIAllowed() { return love::window::isHighDPIAllowed(); }
double getDPIScale() { return instance()->getDPIScale(); }
double getNativeDPIScale() { return instance()->getNativeDPIScale(); }
double toPixels(double value) { return instance()->toPixels(value); }
double fromPixels(double value) { return instance()->fromPixels(value); }

bool showMessageBox(const std::string &title, const std::string &message, MessageBoxType type, bool attachToWindow)
{
	return instance()->showMessageBox(title, message, convert<LoveWindow::MessageBoxType>(type), attachToWindow);
}

int showMessageBox(const std::string &title, const std::string &message, const MessageBoxButtons &buttons, MessageBoxType type, bool attachToWindow)
{
	if (buttons.buttons.empty())
		throw love::Exception("Must have at least one messagebox button.");

	LoveWindow::MessageBoxData data = {};
	data.type = convert<LoveWindow::MessageBoxType>(type);
	data.title = title;
	data.message = message;
	data.buttons = buttons.buttons;
	data.enterButtonIndex = buttons.enter.value_or(0);
	data.escapeButtonIndex = buttons.escape.value_or((int) buttons.buttons.size() - 1);
	data.attachToWindow = attachToWindow;
	return instance()->showMessageBox(data);
}

using FileDialogCallback = std::function<void(const FileDialogResult &)>;

static void onFileDialog(void *context, const std::vector<std::string> &files, const char *filter, const char *error)
{
	std::unique_ptr<FileDialogCallback> callback((FileDialogCallback *) context);
	FileDialogResult result;
	result.files = files;
	if (filter)
		result.filter = filter;
	if (error)
		result.error = error;
	(*callback)(result);
}

void showFileDialog(FileDialogType type, const FileDialogCallback &callback, const FileDialogSettings &settings)
{
	LoveWindow::FileDialogData data = {};
	data.type = convert<LoveWindow::FileDialogType>(type);
	data.title = settings.title;
	data.acceptLabel = settings.acceptLabel;
	data.cancelLabel = settings.cancelLabel;
	data.defaultName = settings.defaultName;
	for (const auto &filter : settings.filters)
		data.filters.push_back({filter.name, filter.pattern});
	data.multiSelect = settings.multiSelect;
	data.attachToWindow = settings.attachToWindow;
	instance()->showFileDialog(data, onFileDialog, new FileDialogCallback(callback));
}

SystemTheme getSystemTheme() { return convert<SystemTheme>(instance()->getSystemTheme()); }
void *getHandle() { return instance()->getHandle(); }

}
}
