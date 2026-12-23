#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#if defined(FERVOR_STATIC)
#define FERVOR_API
#elif defined(_WIN32)
#ifdef FERVOR_BUILD
#define FERVOR_API __declspec(dllexport)
#else
#define FERVOR_API __declspec(dllimport)
#endif
#else
#define FERVOR_API __attribute__((visibility("default")))
#endif

// Declares conversions between an enum and the names LOVE uses for its values.
// fromString returns false and leaves the output untouched for unknown names.
#define FERVOR_ENUM(E) \
	FERVOR_API const char *toString(E value); \
	FERVOR_API bool fromString(const std::string &name, E &value)

namespace love
{
class Object;
}

namespace fervor
{

// Every error reported by the engine derives from this class.
class FERVOR_API Exception : public std::exception
{
public:
	~Exception() override;
};

// A reference-counted handle to an engine object. Copies refer to the same
// object. A default constructed handle is empty, and using it throws. Handles
// that still exist when the engine shuts down become empty.
class FERVOR_API Object
{
public:
	Object() = default;
	Object(const Object &other);
	Object(Object &&other) noexcept : reference(std::exchange(other.reference, nullptr)) {}
	Object &operator=(Object other) noexcept { std::swap(reference, other.reference); return *this; }
	~Object();

	// Drops this handle's reference and makes it empty.
	void release() { *this = Object(); }

	explicit operator bool() const;
	bool operator==(const Object &other) const;
	bool operator!=(const Object &other) const { return !(*this == other); }

private:
	friend struct Access;
	struct Reference;
	Reference *reference = nullptr;
};

struct Vec2
{
	float x = 0, y = 0;

	Vec2 operator+(Vec2 v) const { return {x + v.x, y + v.y}; }
	Vec2 operator-(Vec2 v) const { return {x - v.x, y - v.y}; }
	Vec2 operator*(float s) const { return {x * s, y * s}; }
	Vec2 operator/(float s) const { return {x / s, y / s}; }
	Vec2 operator-() const { return {-x, -y}; }
	Vec2 &operator+=(Vec2 v) { return *this = *this + v; }
	Vec2 &operator-=(Vec2 v) { return *this = *this - v; }
	Vec2 &operator*=(float s) { return *this = *this * s; }
	bool operator==(Vec2 v) const { return x == v.x && y == v.y; }
	bool operator!=(Vec2 v) const { return !(*this == v); }
};

struct Vec3
{
	float x = 0, y = 0, z = 0;

	Vec3 operator+(Vec3 v) const { return {x + v.x, y + v.y, z + v.z}; }
	Vec3 operator-(Vec3 v) const { return {x - v.x, y - v.y, z - v.z}; }
	Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
	Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
	Vec3 operator-() const { return {-x, -y, -z}; }
	Vec3 &operator+=(Vec3 v) { return *this = *this + v; }
	Vec3 &operator-=(Vec3 v) { return *this = *this - v; }
	Vec3 &operator*=(float s) { return *this = *this * s; }
	bool operator==(Vec3 v) const { return x == v.x && y == v.y && z == v.z; }
	bool operator!=(Vec3 v) const { return !(*this == v); }
};

// A rotation in three dimensions. The default is no rotation. The math module has
// functions that create rotations.
struct Quat
{
	float x = 0, y = 0, z = 0, w = 1;

	// The result rotates by q first.
	Quat operator*(const Quat &q) const
	{
		return {w * q.x + x * q.w + y * q.z - z * q.y, w * q.y - x * q.z + y * q.w + z * q.x,
			w * q.z + x * q.y - y * q.x + z * q.w, w * q.w - x * q.x - y * q.y - z * q.z};
	}
	Vec3 operator*(Vec3 v) const
	{
		Quat r = *this * Quat{v.x, v.y, v.z, 0} * inverse();
		return {r.x, r.y, r.z};
	}
	Quat inverse() const { return {-x, -y, -z, w}; }
	bool operator==(const Quat &q) const { return x == q.x && y == q.y && z == q.z && w == q.w; }
	bool operator!=(const Quat &q) const { return !(*this == q); }
};

struct Vec4
{
	float x = 0, y = 0, z = 0, w = 0;

	bool operator==(Vec4 v) const { return x == v.x && y == v.y && z == v.z && w == v.w; }
	bool operator!=(Vec4 v) const { return !(*this == v); }
};

struct Size
{
	int width = 0, height = 0;

	bool operator==(Size s) const { return width == s.width && height == s.height; }
	bool operator!=(Size s) const { return !(*this == s); }
};

struct Rect
{
	float x = 0, y = 0, width = 0, height = 0;

	bool operator==(const Rect &r) const { return x == r.x && y == r.y && width == r.width && height == r.height; }
	bool operator!=(const Rect &r) const { return !(*this == r); }
};

struct IntRect
{
	int x = 0, y = 0, width = 0, height = 0;
};

// Components are in the range [0, 1].
struct Color
{
	float r = 1, g = 1, b = 1, a = 1;

	Color() = default;
	Color(float r, float g, float b, float a = 1) : r(r), g(g), b(b), a(a) {}
	bool operator==(const Color &c) const { return r == c.r && g == c.g && b == c.b && a == c.a; }
	bool operator!=(const Color &c) const { return !(*this == c); }
};

// A closed interval, used for values that are chosen at random.
struct Interval
{
	float min = 0, max = 0;

	Interval() = default;
	Interval(float value) : min{value}, max{value} {}
	Interval(float min, float max) : min{min}, max{max} {}
};

// Used as the default vertical scale, which then equals the horizontal one.
constexpr float SAME_SCALE = std::numeric_limits<float>::quiet_NaN();

struct Version
{
	int major = 0, minor = 0, revision = 0;
};

FERVOR_API Version getVersion();

// Returns the version of LOVE that the engine is based on.
FERVOR_API Version getLoveVersion();

enum class PixelFormat
{
	Unknown, Normal, HDR, R8Unorm, R8Int, R8Uint, R16Unorm, R16Float, R16Int, R16Uint,
	R32Float, R32Int, R32Uint, RG8Unorm, RG8Int, RG8Uint, LA8Unorm, RG16Unorm, RG16Float,
	RG16Int, RG16Uint, RG32Float, RG32Int, RG32Uint, RGBA8Unorm, RGBA8Srgb, BGRA8Unorm,
	BGRA8Srgb, RGBA8Int, RGBA8Uint, RGBA16Unorm, RGBA16Float, RGBA16Int, RGBA16Uint,
	RGBA32Float, RGBA32Int, RGBA32Uint, RGBA4Unorm, RGB5A1Unorm, RGB565Unorm, RGB10A2Unorm,
	RGB10A2Uint, RG11B10Float, Stencil8, Depth16Unorm, Depth24Unorm, Depth32Float,
	Depth24UnormStencil8, Depth32FloatStencil8, DXT1Unorm, DXT1Srgb, DXT3Unorm, DXT3Srgb,
	DXT5Unorm, DXT5Srgb, BC4Unorm, BC4Snorm, BC5Unorm, BC5Snorm, BC6HUfloat, BC6HFloat,
	BC7Unorm, BC7Srgb, PVR1RGB2Unorm, PVR1RGB2Srgb, PVR1RGB4Unorm, PVR1RGB4Srgb,
	PVR1RGBA2Unorm, PVR1RGBA2Srgb, PVR1RGBA4Unorm, PVR1RGBA4Srgb, ETC1Unorm, ETC2RGBUnorm,
	ETC2RGBSrgb, ETC2RGBAUnorm, ETC2RGBASrgb, ETC2RGBA1Unorm, ETC2RGBA1Srgb, EACRUnorm,
	EACRSnorm, EACRGUnorm, EACRGSnorm, ASTC_4x4Unorm, ASTC_5x4Unorm, ASTC_5x5Unorm,
	ASTC_6x5Unorm, ASTC_6x6Unorm, ASTC_8x5Unorm, ASTC_8x6Unorm, ASTC_8x8Unorm, ASTC_10x5Unorm,
	ASTC_10x6Unorm, ASTC_10x8Unorm, ASTC_10x10Unorm, ASTC_12x10Unorm, ASTC_12x12Unorm,
	ASTC_4x4Srgb, ASTC_5x4Srgb, ASTC_5x5Srgb, ASTC_6x5Srgb, ASTC_6x6Srgb, ASTC_8x5Srgb,
	ASTC_8x6Srgb, ASTC_8x8Srgb, ASTC_10x5Srgb, ASTC_10x6Srgb, ASTC_10x8Srgb, ASTC_10x10Srgb,
	ASTC_12x10Srgb, ASTC_12x12Srgb,
};
FERVOR_ENUM(PixelFormat);

}
