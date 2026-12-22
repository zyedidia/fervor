#include "internal.h"

#include "fervor/game.h"
#include "fervor/system.h"
#include "fervor/timer.h"

#include "audio/Audio.h"
#include "audio/null/Audio.h"
#include "audio/openal/Audio.h"
#include "common/deprecation.h"
#include "data/DataModule.h"
#include "event/sdl/Event.h"
#include "filesystem/physfs/Filesystem.h"
#include "font/freetype/Font.h"
#include "graphics/Graphics.h"
#include "image/Image.h"
#include "joystick/sdl/JoystickModule.h"
#include "keyboard/sdl/Keyboard.h"
#include "math/MathModule.h"
#include "mouse/sdl/Mouse.h"
#include "physics/box2d/Physics.h"
#include "sensor/sdl/Sensor.h"
#include "sound/lullaby/Sound.h"
#include "system/sdl/System.h"
#include "thread/ThreadModule.h"
#include "timer/Timer.h"
#include "touch/sdl/Touch.h"
#include "video/theora/Video.h"
#include "window/sdl/Window.h"

// Games define the main function themselves.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_main.h>

#include "libraries/utf8/utf8.h"

#include <algorithm>
#include <cstdio>

#ifdef LOVE_EMSCRIPTEN
#include <emscripten.h>
#endif

#ifdef LOVE_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

// This has to come after the other headers, which conflict with windows.h.
#include "common/utf8.h"
#endif

namespace fervor
{

using event::Quit;
using NewGame = std::function<std::unique_ptr<Game>()>;

// Text has to be valid UTF-8 to be drawn.
static std::string replaceInvalid(const std::string &text)
{
	std::string result;
	auto start = text.begin();
	while (start != text.end())
	{
		auto invalid = utf8::find_invalid(start, text.end());
		result.append(start, invalid);
		if (invalid == text.end())
			break;
		result += '?';
		start = invalid + 1;
	}
	return result;
}

// Displays an uncaught exception in the window.
class ErrorScreen
{
public:
	ErrorScreen(const std::string &message)
		: message(replaceInvalid(message))
		, text("Error\n\n" + this->message + "\n\nPress Ctrl+C or tap to copy this error")
	{
		if (!graphics::isCreated() || !window::isOpen())
			window::setMode(800, 600);

		mouse::setVisible(true);
		mouse::setGrabbed(false);
		mouse::setRelativeMode(false);
		if (mouse::isCursorSupported())
			mouse::setCursor();
		if (love::Module::getInstance<love::Module>(love::Module::M_JOYSTICK))
		{
			for (joystick::Joystick &joystick : joystick::getJoysticks())
				joystick.setVibration();
		}
		if (love::Module::getInstance<love::Module>(love::Module::M_AUDIO))
			audio::stop();

		graphics::reset();
		graphics::setFont(graphics::newFont(15));
	}

	std::optional<Quit> frame()
	{
		event::pump(0.1);
		while (std::optional<event::Event> e = event::poll())
		{
			if (auto quit = std::get_if<Quit>(&*e))
				return Quit{quit->exitCode != 0 ? quit->exitCode : 1, quit->restart};
			if (auto key = std::get_if<event::KeyPressed>(&*e))
			{
				if (key->key == keyboard::Key::Escape)
					return Quit{1};
				if (key->key == keyboard::Key::C && keyboard::isDown(keyboard::Key::LeftCtrl, keyboard::Key::RightCtrl))
					copy();
			}
			if (std::holds_alternative<event::TouchPressed>(*e))
				copy();
		}

		if (graphics::isActive())
		{
			const float margin = 60;
			graphics::origin();
			graphics::clear(89 / 255.0f, 157 / 255.0f, 220 / 255.0f);
			graphics::printf(text, margin, margin, graphics::getWidth() - margin * 2);
			graphics::present();
		}
		return {};
	}

private:
	void copy()
	{
		system::setClipboardText(message);
		if (!copied)
			text += "\n\nCopied to clipboard!";
		copied = true;
	}

	std::string message;
	std::string text;
	bool copied = false;
};

#ifdef LOVE_WINDOWS
static void openConsole()
{
	if (!AttachConsole(ATTACH_PARENT_PROCESS))
	{
		// The process already has a console in this case.
		if (GetLastError() == ERROR_ACCESS_DENIED)
			return;
		if (!AllocConsole())
			return;
	}
	freopen("CONOUT$", "w", stdout);
	freopen("CONIN$", "r", stdin);
	freopen("CONOUT$", "w", stderr);
}
#endif

// Removes leading dots and the extension from the name of an executable, and
// replaces other dots.
static std::string getDefaultIdentity(std::string name)
{
	name.erase(0, name.find_first_not_of('.'));
	name.erase(std::min(name.rfind('.'), name.size()));
	std::replace(name.begin(), name.end(), '.', '_');
	return name;
}

// Owns a game and the modules of the engine.
class Engine
{
public:
	Engine(const NewGame &newGame, const std::string &arg0, const std::vector<std::string> &args)
		: newGame(newGame)
		, arg0(arg0)
		, args(args)
	{
	}

	~Engine()
	{
		stop();
	}

	// Runs one iteration of the current stage, which is startup, the main loop
	// or the error screen.
	std::optional<Quit> step()
	{
		try
		{
			return iterate();
		}
		catch (const std::exception &e)
		{
			std::fprintf(stderr, "Error: %s\n", e.what());
			if (errorScreen || !showError(e.what()))
				throw;
		}
		return {};
	}

	void stop()
	{
		errorScreen.reset();
		game.reset();
		// Objects have to be destroyed before the modules they depend on. This is
		// repeated because destructors can start threads and create objects.
		bool active;
		do
		{
			active = thread::stopThreads();
			active = dropPending() || active;
			active = Access::releaseAll() || active;
		} while (active);

		steam::stop();
		if (modules.empty())
			return;
		while (!modules.empty())
			modules.pop_back();
		love::deinitDeprecation();
	}

private:
	std::optional<Quit> iterate()
	{
		updateWithoutThreads();
		steam::update();
		if (errorScreen)
			return errorScreen->frame();
		if (!started)
		{
			start();
			return {};
		}
		return game->frame();
	}

	void start()
	{
		started = true;
		game = newGame();
		config.args = args;
		std::exception_ptr configError;
		try
		{
			game->conf(config);
		}
		catch (const std::exception &)
		{
			if (!config.errorScreen)
				throw;
			// The default settings are used to show the error.
			configError = std::current_exception();
			config = Config();
		}

#ifdef LOVE_WINDOWS
		if (config.console)
			openConsole();
#endif

		love::initDeprecation();
		SDL_SetMainReady();
		SDL_SetAppMetadata(config.window.title.c_str(), nullptr, nullptr);
		// The mouse module uses the video driver, which could otherwise open the
		// input devices of a computer without a display.
		if (config.modules.window)
			SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
		else
			SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
		addModules();
		timer::setTickRate(config.tickRate);
		openWindow();
		if (configError)
			std::rethrow_exception(configError);

		// The first event pumps can take a while on some systems.
		event::pump();
		event::pump();

		game->load(args);
		// The time that loading takes is not a part of the first frame.
		timer::step();

		love::event::Event::ModalDrawData modalDraw = {};
		modalDraw.draw = onModalDraw;
		modalDraw.context = this;
		love::Module::getInstance<love::event::Event>(love::Module::M_EVENT)->setDefaultModalDrawData(modalDraw);
	}

	// Destroys values that are waiting to be received by the game. Returns false
	// if there were none.
	bool dropPending()
	{
		bool dropped = false;
		if (auto graphics = love::Module::getInstance<love::graphics::Graphics>(love::Module::M_GRAPHICS))
			dropped = graphics->cancelScreenshots();
		if (auto event = love::Module::getInstance<love::event::Event>(love::Module::M_EVENT))
		{
			love::event::Message *message = nullptr;
			while (event->poll(message))
			{
				message->release();
				dropped = true;
			}
		}
		if (auto thread = love::Module::getInstance<love::thread::ThreadModule>(love::Module::M_THREAD))
			dropped = thread->clearChannels() || dropped;
		return dropped;
	}

	// Audio and video are decoded in threads if possible.
	void updateWithoutThreads()
	{
		if (thread::isSupported())
			return;
		if (auto audio = love::Module::getInstance<love::audio::Audio>(love::Module::M_AUDIO))
			audio->update();
		if (auto video = love::Module::getInstance<love::video::Video>(love::Module::M_VIDEO))
			video->update();
	}

	template <typename T>
	T *add(T *module)
	{
		modules.emplace_back(module, love::Acquire::NORETAIN);
		return module;
	}

	void addModules()
	{
		addFilesystem();

		love::graphics::setGammaCorrect(config.graphics.gammaCorrect);
		love::graphics::setLowPowerPreferred(config.graphics.lowPower);
		if (!config.graphics.renderers.empty())
			love::graphics::setRenderers(convertAll<love::graphics::Renderer>(config.graphics.renderers));
		love::window::setHighDPIAllowed(config.highDPI);
		love::touch::setTrackpadTouch(config.trackpadTouch);
		love::audio::Audio::setMixWithSystem(config.audio.mixWithSystem);
		love::audio::setRequestRecordingPermission(config.audio.microphone);

		add(new love::data::DataModule());
		add(new love::thread::ThreadModule());
		add(new love::timer::Timer());
		add(new love::event::sdl::Event());
		add(new love::keyboard::sdl::Keyboard());
		if (config.modules.joystick)
			add(new love::joystick::sdl::JoystickModule());
		add(new love::mouse::sdl::Mouse());
		if (config.modules.touch)
			add(new love::touch::sdl::Touch());
		add(new love::sound::lullaby::Sound());
		add(new love::system::sdl::System());
		if (config.modules.sensor)
			add(new love::sensor::sdl::Sensor());
		if (config.modules.audio)
			addAudio();
		add(new love::image::Image());
		if (config.modules.video)
			add(new love::video::theora::Video());
		add(new love::font::freetype::Font());
		if (config.modules.window)
			add(new love::window::sdl::Window());
		if (config.modules.window && config.modules.graphics)
			add(love::graphics::Graphics::createInstance());
		add(new love::math::Math());
		if (config.modules.physics)
			add(new love::physics::box2d::Physics());
	}

	void addAudio()
	{
		try
		{
			add(new love::audio::openal::Audio());
		}
		catch (const love::Exception &e)
		{
			std::fprintf(stderr, "%s\n", e.what());
			add(new love::audio::null::Audio());
		}
	}

	void addFilesystem()
	{
		auto fs = add(new love::filesystem::physfs::Filesystem());
		fs->init(arg0.c_str());
		fs->setFused(true);

		std::string executable = fs->getExecutablePath();
		if (executable.empty())
			executable = arg0;
		size_t slash = executable.find_last_of("/\\");
		std::string directory = slash == std::string::npos ? "" : executable.substr(0, slash + 1);
		std::string name = slash == std::string::npos ? executable : executable.substr(slash + 1);

		if (!config.assets.empty())
		{
			// The resources of an application bundle on macOS are next to the
			// directory of the executable.
			for (const std::string &base : {directory, directory + "../Resources/", std::string()})
			{
				if (fs->setSource((base + config.assets).c_str()))
					break;
			}
		}

		std::string identity = config.identity;
		if (identity.empty())
			identity = getDefaultIdentity(name);
		if (identity.empty())
			identity = "fervorgame";
		filesystem::setIdentity(identity, config.appendIdentity);
	}

	void openWindow()
	{
		if (!config.modules.window || !config.window.open)
			return;
		if (!config.window.icon.empty())
			window::setIcon(image::newImageData(config.window.icon));
		window::setTitle(config.window.title);
		if (!window::setMode(config.window.width, config.window.height, config.window.settings))
			throw love::Exception("Could not set window mode.");
	}

	bool showError(const std::string &message)
	{
		if (!config.errorScreen || !love::Module::getInstance<love::Module>(love::Module::M_WINDOW))
			return false;
		try
		{
			errorScreen = std::make_unique<ErrorScreen>(message);
		}
		catch (const std::exception &)
		{
			window::showMessageBox("Error", message, window::MessageBoxType::Error, false);
			return false;
		}
		return true;
	}

	// Draws the game while the system blocks event processing, such as when a
	// window is resized. The event module catches errors, and throws them when the
	// system is done.
	static void onModalDraw(void *context, love::Variant *exitCode, love::Variant *)
	{
		std::optional<Quit> quit;
		try
		{
			quit = static_cast<Engine *>(context)->iterate();
		}
		catch (const std::exception &)
		{
			throw;
		}
		catch (...)
		{
			throw love::Exception("Unknown exception");
		}
		if (quit)
			*exitCode = quit->restart ? love::Variant(std::string("restart")) : love::Variant((double) quit->exitCode);
	}

	NewGame newGame;
	std::string arg0;
	std::vector<std::string> args;

	Config config;
	std::unique_ptr<Game> game;
	std::unique_ptr<ErrorScreen> errorScreen;
	bool started = false;
	// Modules are destroyed in the reverse order of their creation.
	std::vector<love::StrongRef<love::Module>> modules;
};

#ifdef LOVE_EMSCRIPTEN

struct WebLoop
{
	std::function<std::unique_ptr<Engine>()> newEngine;
	std::unique_ptr<Engine> engine;
};

static void webFrame(void *arg)
{
	auto loop = static_cast<WebLoop *>(arg);
	std::optional<Quit> quit = loop->engine->step();
	if (!quit)
		return;

	loop->engine.reset();
	if (quit->restart)
		loop->engine = loop->newEngine();
	else
	{
		delete loop;
		emscripten_cancel_main_loop();
	}
}

#endif

static std::vector<std::string> getArguments(int argc, char **argv)
{
#ifdef LOVE_WINDOWS
	// The arguments of main are not encoded as UTF-8.
	if (argv && argv == __argv)
	{
		std::vector<std::string> args;
		LPWSTR *wide = CommandLineToArgvW(GetCommandLineW(), &argc);
		for (int i = 0; wide && i < argc; i++)
			args.push_back(love::to_utf8(wide[i]));
		LocalFree(wide);
		return args;
	}
#endif
	return std::vector<std::string>(argv, argv + argc);
}

int run(const NewGame &newGame, int argc, char **argv)
{
	std::vector<std::string> args = getArguments(argc, argv);
	std::string arg0;
	if (!args.empty())
	{
		arg0 = args[0];
		args.erase(args.begin());
	}
	auto newEngine = [=]() { return std::make_unique<Engine>(newGame, arg0, args); };

#ifdef LOVE_EMSCRIPTEN
	emscripten_set_main_loop_arg(webFrame, new WebLoop{newEngine, newEngine()}, 0, false);
	return 0;
#else
	while (true)
	{
		std::unique_ptr<Engine> engine = newEngine();
		std::optional<Quit> quit;
		while (!quit)
			quit = engine->step();
		if (!quit->restart)
			return quit->exitCode;
	}
#endif
}

}
