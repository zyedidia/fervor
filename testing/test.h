#pragma once

#include <fervor/fervor.h>

#include <cmath>
#include <sstream>

using namespace fervor;

// Registers a test. The group is the name of the module that it covers.
#define TEST(GROUP, NAME) \
	static void GROUP##_##NAME(); \
	static const bool GROUP##_##NAME##_registered = addTest(#GROUP, #NAME, GROUP##_##NAME); \
	static void GROUP##_##NAME()

#define CHECK(CONDITION) check((bool) (CONDITION), #CONDITION, __FILE__, __LINE__)
#define CHECK_EQ(ACTUAL, EXPECTED) checkEqual(ACTUAL, EXPECTED, #ACTUAL, __FILE__, __LINE__)
#define CHECK_NEAR(ACTUAL, EXPECTED, TOLERANCE) \
	check(std::abs((double) (ACTUAL) - (double) (EXPECTED)) <= (TOLERANCE), #ACTUAL " is close to " #EXPECTED, __FILE__, __LINE__)
#define CHECK_THROWS(EXPRESSION) \
	do \
	{ \
		bool threw = false; \
		try { (void) (EXPRESSION); } catch (const Exception &) { threw = true; } \
		check(threw, #EXPRESSION " throws", __FILE__, __LINE__); \
	} while (false)
#define SKIP(REASON) \
	do \
	{ \
		skip(REASON); \
		return; \
	} while (false)

bool addTest(const char *group, const char *name, void (*function)());
void check(bool passed, const std::string &message, const char *file, int line);
void skip(const std::string &reason);

struct ImageTolerance
{
	// The allowed difference of each color component, out of 255.
	int color = 0;
	// Also accepts the colors of neighboring pixels at this distance.
	int pixels = 0;
};

// Compares an image or texture to one of LOVE's reference images.
void checkImage(const image::ImageData &image, const std::string &name, ImageTolerance tolerance = {});
void checkImage(const graphics::Texture &texture, const std::string &name, ImageTolerance tolerance = {});

template <typename T>
std::string describe(const T &value)
{
	std::ostringstream stream;
	if constexpr (std::is_enum_v<T>)
		stream << (int) value;
	else
		stream << value;
	return stream.str();
}

inline std::string describe(Vec2 v) { return describe(v.x) + ", " + describe(v.y); }
inline std::string describe(Vec3 v) { return describe(v.x) + ", " + describe(v.y) + ", " + describe(v.z); }
inline std::string describe(const Quat &q) { return describe(q.x) + ", " + describe(q.y) + ", " + describe(q.z) + ", " + describe(q.w); }
inline std::string describe(Size s) { return describe(s.width) + "x" + describe(s.height); }
inline std::string describe(const Color &c) { return describe(c.r) + ", " + describe(c.g) + ", " + describe(c.b) + ", " + describe(c.a); }
inline std::string describe(const Object &object) { return object ? "object" : "empty"; }

template <typename A, typename B>
void checkEqual(const A &actual, const B &expected, const char *expression, const char *file, int line)
{
	bool equal = actual == expected;
	check(equal, equal ? "" : std::string(expression) + " is " + describe(actual) + " instead of " + describe(expected), file, line);
}
