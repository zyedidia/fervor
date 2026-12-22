#include <fervor/fervor.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <stdexcept>

using namespace fervor;

// These tests run complete games one after another.

static int failures = 0;

static void check(bool passed, const char *message)
{
	std::printf("%s %s\n", passed ? "pass" : "FAIL", message);
	failures += passed ? 0 : 1;
}

static void configure(Config &config)
{
	config.identity = "fervor-tests";
	config.errorScreen = false;
	graphics::Renderer renderer;
	const char *name = std::getenv("FERVOR_TEST_RENDERER");
	if (name && fromString(name, renderer))
		config.graphics.renderers = {renderer};
	config.window.width = 100;
	config.window.height = 100;
}

static std::vector<std::string> calls;

class CallbackGame : public Game
{
	void conf(Config &config) override { configure(config); calls.push_back("conf"); }
	void load(const std::vector<std::string> &args) override
	{
		calls.push_back("load " + args.at(0));
		event::push(event::KeyPressed{keyboard::Key::Space, keyboard::Scancode::Space, false});
		event::push(event::Custom{"hello", 5});
	}
	void keyPressed(keyboard::Key key, keyboard::Scancode, bool) override { calls.push_back(std::string("key ") + toString(key)); }
	void customEvent(const std::string &name, const std::any &value) override { calls.push_back(name + std::to_string(std::any_cast<int>(value))); }
	void update(double dt) override
	{
		if (frames++ == 0)
			calls.push_back(dt >= 0 ? "update" : "negative dt");
	}
	void draw() override
	{
		if (frames == 1)
			calls.push_back("draw");
		event::quit(3);
	}
	bool quit() override
	{
		calls.push_back("quit");
		return ++quits < 2;
	}

	int frames = 0, quits = 0;
};

static int starts = 0;

class RestartGame : public Game
{
	void conf(Config &config) override { configure(config); }
	void load(const std::vector<std::string> &) override { starts++; }
	void update(double) override { starts < 3 ? event::restart() : event::quit(); }
};

class ThrowingGame : public Game
{
	void conf(Config &config) override { configure(config); }
	void update(double) override { throw std::runtime_error("oops"); }
};

class ErrorScreenGame : public Game
{
	void conf(Config &config) override { configure(config); config.errorScreen = true; }
	void draw() override
	{
		event::quit();
		throw std::runtime_error("shown on the error screen");
	}
};

class HeadlessGame : public Game
{
	void conf(Config &config) override
	{
		configure(config);
		config.modules.window = false;
		config.modules.audio = false;
	}
	void update(double) override
	{
		try
		{
			graphics::getWidth();
		}
		catch (const Exception &)
		{
			event::quit(8);
		}
	}
};

static math::BezierCurve globalCurve;
static graphics::Texture globalTexture, globalCanvas;
static graphics::Font globalFont;
static graphics::Shader globalShader;
static physics::World globalWorld;
static physics::Shape globalShape;
static int globalStarts = 0;

class GlobalHandleGame : public Game
{
	void conf(Config &config) override { configure(config); }
	void load(const std::vector<std::string> &) override
	{
		if (globalCurve || globalTexture || globalCanvas || globalFont || globalShader || globalWorld || globalShape)
			throw std::runtime_error("a handle is not empty");
		globalCurve = math::newBezierCurve({{0, 0}, {1, 1}});
		globalTexture = graphics::newTexture(image::newImageData(4, 4));
		globalCanvas = graphics::newCanvas(4, 4);
		globalFont = graphics::newFont(10);
		globalShader = graphics::newShader("vec4 effect(vec4 c, Image t, vec2 tc, vec2 pc) { return c; }");
		globalWorld = physics::newWorld();
		globalShape = physics::newChainShape(physics::newBody(globalWorld), true, {{0, 0}, {5, 0}, {5, 5}});
		globalStarts++;
	}
	void draw() override { globalStarts < 3 ? event::restart() : event::quit(); }
};

static std::atomic<int> endedThreads(0);

class ThreadGame : public Game
{
	void conf(Config &config) override { configure(config); }
	void load(const std::vector<std::string> &) override
	{
		start([]() { thread::newChannel().demand(); });
		start([]() { thread::newChannel().supply(1); });
		start([]() { while (true) timer::sleep(0.001); });
		start([]() { while (true) timer::sleep(1000); });
		start([]() { while (!thread::isStopping()) {} });
		thread::Channel ping = thread::newChannel(), pong = thread::newChannel();
		start([=]() mutable { while (true) { ping.push(1); pong.demand(); } });
		start([=]() mutable { while (true) { ping.demand(); pong.supply(1); } });
		start([]()
		{
			sound::SoundData sound = sound::newSoundData(1000);
			while (true)
			{
				audio::newSource(sound).play();
				timer::sleep(0.001);
			}
		});
		thread::Thread waited = thread::newThread([]() { thread::newChannel().demand(); });
		waited.start();
		start([waited]() mutable { waited.wait(); });
	}
	void update(double) override
	{
		if (timer::getTime() > 0.2)
			event::quit();
	}
	void start(const std::function<void()> &function)
	{
		thread::newThread([function]()
		{
			struct End
			{
				~End() { endedThreads++; }
			} end;
			function();
		}).start();
	}
};

static int lateSteps = 0;

// Destructors that run during shutdown can start threads and send values.
class LateGame : public Game
{
	void conf(Config &config) override { configure(config); }
	void load(const std::vector<std::string> &) override
	{
		thread::getChannel("late").push(onDestroy([]()
		{
			thread::newThread([]()
			{
				lateSteps++;
				thread::getChannel("later").push(onDestroy([]() { physics::newWorld(); lateSteps++; }));
			}).start();
		}));
		event::quit();
	}
	static std::shared_ptr<void> onDestroy(const std::function<void()> &function)
	{
		return std::shared_ptr<void>(nullptr, [=](void *) { function(); });
	}
};

// A server without a window that is updated at a fixed rate.
class TickGame : public Game
{
	void conf(Config &config) override
	{
		configure(config);
		config.modules.window = false;
		config.modules.audio = false;
		config.tickRate = 50;
		check(config.args.size() == 1 && config.args[0] == "argument", "arguments in conf");
	}
	void load(const std::vector<std::string> &) override
	{
		check(timer::getTickRate() == 50, "tick rate");
		start = timer::getTime();
	}
	void update(double dt) override
	{
		constant = constant && dt == 1 / 50.0;
		// Ticks that were missed while the game was busy are made up for.
		if (++ticks == 5)
			timer::sleep(0.1);
		if (ticks < 25)
			return;
		double time = timer::getTime() - start;
		check(constant && time > 0.45 && time < 1, "updates at a fixed rate");
		event::quit();
	}

	double start = 0;
	int ticks = 0;
	bool constant = true;
};

class ConfigErrorGame : public Game
{
	void conf(Config &config) override
	{
		config.errorScreen = showError;
		throw std::runtime_error("invalid \xff UTF-8");
	}
	void load(const std::vector<std::string> &) override { event::quit(5); }

public:
	static bool showError;
};
bool ConfigErrorGame::showError = false;

class ScreenshotGame : public Game
{
	void conf(Config &config) override { configure(config); }
	void draw() override
	{
		switch (frames++)
		{
		case 0:
			graphics::captureScreenshot("missing/screenshot.png");
			break;
		case 1:
			graphics::captureScreenshot([](const image::ImageData &) { throw std::runtime_error("screenshot"); });
			break;
		case 2:
			capture();
			break;
		case 6:
			// One screenshot was made at the end of each of the last frames.
			check(captures == 4, "screenshots requested by callbacks");
			break;
		default:
			event::quit(9);
		}
	}
	std::optional<event::Quit> frame() override
	{
		try
		{
			return Game::frame();
		}
		catch (const std::runtime_error &)
		{
			errors++;
			return {};
		}
	}
	bool quit() override { return errors != 1; }

	void capture() { graphics::captureScreenshot([this](const image::ImageData &) { captures++; capture(); }); }

	int frames = 0, errors = 0, captures = 0;
};

static int droppedValues = 0;

// Values that are never received can use the engine when they are destroyed.
class PendingGame : public Game
{
	void conf(Config &config) override { configure(config); }
	void load(const std::vector<std::string> &) override
	{
		auto value = []()
		{
			return std::shared_ptr<void>(nullptr, [](void *) { physics::newWorld(); droppedValues++; });
		};
		thread::getChannel("pending").push(value());
		event::quit();
		event::push(event::Custom{"pending", value()});
		graphics::captureScreenshot([v = value()](const image::ImageData &) {});
	}
};

class ClosedWindowGame : public Game
{
	void conf(Config &config) override { configure(config); config.window.open = false; }
	void load(const std::vector<std::string> &) override
	{
		int errors = 0;
		const std::function<void()> functions[] = {
			[]() { graphics::reset(); },
			[]() { graphics::clear(0, 0, 0); },
			[]() { graphics::points({{1, 1}}); },
			[]() { graphics::setScissor(0, 0, 1, 1); },
			[]() { graphics::setBlendMode(graphics::BlendMode::Add); },
			[]() { graphics::setWireframe(true); },
			[]() { graphics::present(); },
			[]() { graphics::getRendererInfo(); },
		};
		for (const auto &function : functions)
		{
			try
			{
				function();
			}
			catch (const Exception &)
			{
				errors++;
			}
		}
		event::quit(errors);
	}
};

int main(int, char **argv)
{
	char arg[] = "argument";
	char *args[] = {argv[0], arg};
	check(run<CallbackGame>(2, args) == 3, "exit code");
	const std::vector<std::string> expected = {"conf", "load argument", "key space", "hello5", "update", "draw", "quit", "quit"};
	check(calls == expected, "callback order");
	for (const std::string &call : calls)
		std::printf("  %s\n", call.c_str());

	check(run<RestartGame>(1, args) == 0 && starts == 3, "restart");

	bool threw = false;
	try
	{
		run<ThrowingGame>(1, args);
	}
	catch (const std::runtime_error &e)
	{
		threw = std::string(e.what()) == "oops";
	}
	check(threw, "exceptions without an error screen");
	check(run<ErrorScreenGame>(1, args) == 1, "error screen");
	check(run<HeadlessGame>(1, args) == 8, "game without a window");
	check(run<GlobalHandleGame>(1, args) == 0 && globalStarts == 3 && !globalTexture, "handles that outlive the engine");
	check(run<ThreadGame>(1, args) == 0 && endedThreads == 9, "threads that are running at the end");
	check(run<ScreenshotGame>(1, args) == 9, "errors in screenshot callbacks");
	check(run<PendingGame>(1, args) == 0 && droppedValues == 3, "values that are never received");
	check(run<LateGame>(1, args) == 0 && lateSteps == 2, "destructors that use the engine");
	check(run<TickGame>(2, args) == 0 && timer::getTime() > 0, "game with a tick rate");
	check(run<ClosedWindowGame>(1, args) == 8, "graphics without a window");

	threw = false;
	try
	{
		run<ConfigErrorGame>(1, args);
	}
	catch (const std::runtime_error &)
	{
		threw = true;
	}
	check(threw, "errors in conf");
	return failures > 0 ? 1 : 0;
}
