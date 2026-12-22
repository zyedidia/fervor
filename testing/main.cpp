#include "test.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>

struct TestCase
{
	std::string group;
	std::string name;
	void (*function)();
};

static std::vector<TestCase> &getTests()
{
	static std::vector<TestCase> tests;
	return tests;
}

static int failedChecks = 0;
static std::string skipReason;

bool addTest(const char *group, const char *name, void (*function)())
{
	getTests().push_back({group, name, function});
	return true;
}

void check(bool passed, const std::string &message, const char *file, int line)
{
	if (passed)
		return;
	failedChecks++;
	std::printf("  %s:%d: failed: %s\n", file, line, message.c_str());
}

void skip(const std::string &reason)
{
	skipReason = reason;
}

static bool isClose(const Color &a, const Color &b, float tolerance)
{
	return std::abs(a.r - b.r) <= tolerance && std::abs(a.g - b.g) <= tolerance
		&& std::abs(a.b - b.b) <= tolerance && std::abs(a.a - b.a) <= tolerance;
}

void checkImage(const image::ImageData &image, const std::string &name, ImageTolerance tolerance)
{
	// Browsers rasterize edges slightly differently.
	int allowedDifferences = 0;
	if (system::getOS() == "Web")
	{
		tolerance.pixels = std::max(tolerance.pixels, 1);
		tolerance.color = std::max(tolerance.color, 3);
		allowedDifferences = 2;
	}
	image::ImageData expected = image::newImageData("expected/love.test.graphics." + name + ".png");
	float colorTolerance = tolerance.color / 255.0f + 0.0001f;
	int width = image.getWidth(), height = image.getHeight();
	int differences = 0;
	float largest = 0;
	std::string first;
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			Color color = image.getPixel(x, y);
			bool matches = false;
			Color e = expected.getPixel(x, y);
			for (float d : {color.r - e.r, color.g - e.g, color.b - e.b, color.a - e.a})
				largest = std::max(largest, std::abs(d) * 255);
			for (int ey = std::max(0, y - tolerance.pixels); ey <= std::min(height - 1, y + tolerance.pixels); ey++)
			{
				for (int ex = std::max(0, x - tolerance.pixels); ex <= std::min(width - 1, x + tolerance.pixels); ex++)
					matches = matches || isClose(color, expected.getPixel(ex, ey), colorTolerance);
			}
			if (!matches && differences++ == 0)
				first = describe(Vec2{(float) x, (float) y}) + " is " + describe(color) + " instead of " + describe(e);
		}
	}
	if (differences > allowedDifferences)
		image.encode(image::EncodedFormat::PNG, name + ".png");
	check(differences <= allowedDifferences, name + " has " + std::to_string(differences) + " different pixels, by up to " + std::to_string((int) largest) + ", the pixel at " + first, __FILE__, __LINE__);
}

void checkImage(const graphics::Texture &texture, const std::string &name, ImageTolerance tolerance)
{
	checkImage(graphics::readbackTexture(texture), name, tolerance);
}

// Runs the tests of the groups that are given as arguments, or all of them.
class TestGame : public Game
{
	void conf(Config &config) override
	{
		config.identity = "fervor-tests";
		config.errorScreen = false;
		// The other renderers can be tested by naming one in the environment.
		graphics::Renderer renderer;
		const char *name = std::getenv("FERVOR_TEST_RENDERER");
		if (name && fromString(name, renderer))
			config.graphics.renderers = {renderer};
		// Allows testing the other modules on machines without a display.
		if (std::getenv("FERVOR_TEST_HEADLESS"))
			config.modules.window = false;
		config.window.title = "fervor tests";
		config.window.width = 360;
		config.window.height = 240;
		config.window.settings.resizable = true;
		config.window.settings.depth = true;
		config.window.settings.stencil = true;
		config.window.settings.useDPIScale = false;
	}

	void load(const std::vector<std::string> &args) override
	{
		bool headless = std::getenv("FERVOR_TEST_HEADLESS") != nullptr;
		if (!headless)
		{
			graphics::RendererInfo info = graphics::getRendererInfo();
			std::printf("%s %s, %s\n", info.name.c_str(), info.version.c_str(), info.device.c_str());
		}

		int failed = 0, skipped = 0, passed = 0;
		for (const TestCase &test : getTests())
		{
			if (!args.empty() && std::find(args.begin(), args.end(), test.group) == args.end())
				continue;

			failedChecks = 0;
			skipReason.clear();
			if (!headless)
			{
				graphics::reset();
				graphics::setDefaultFilter(graphics::FilterMode::Nearest);
				graphics::setLineStyle(graphics::LineStyle::Rough);
			}
			try
			{
				test.function();
			}
			catch (const std::exception &e)
			{
				check(false, std::string("uncaught exception: ") + e.what(), test.name.c_str(), 0);
			}

			const char *result = "pass";
			if (failedChecks > 0)
				result = "FAIL";
			else if (!skipReason.empty())
				result = "skip";
			(failedChecks > 0 ? failed : skipReason.empty() ? passed : skipped)++;
			std::printf("%s %s.%s %s\n", result, test.group.c_str(), test.name.c_str(), skipReason.c_str());
		}
		std::printf("%d passed, %d failed, %d skipped\n", passed, failed, skipped);
		std::fflush(stdout);
		event::quit(failed > 0 || passed == 0 ? 1 : 0);
	}
};

FERVOR_MAIN(TestGame)
