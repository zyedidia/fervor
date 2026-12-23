#pragma once

#include "core.h"

#include <optional>

namespace fervor
{
namespace math
{

enum class MatrixLayout
{
	RowMajor, ColumnMajor,
};
FERVOR_ENUM(MatrixLayout);

FERVOR_API float dot(Vec3 a, Vec3 b);
FERVOR_API Vec3 cross(Vec3 a, Vec3 b);
FERVOR_API float length(Vec3 v);
// Returns a vector with a length of 1, or the same vector if it is zero.
FERVOR_API Vec3 normalize(Vec3 v);

// Returns a counterclockwise rotation when looking against the axis.
FERVOR_API Quat rotation(Vec3 axis, float angle);
// Returns the rotation of something that looks along the negative Z axis, like
// cameras, when it should look in a direction.
FERVOR_API Quat lookRotation(Vec3 forward, Vec3 up = {0, 1, 0});
// Interpolates between two rotations.
FERVOR_API Quat slerp(const Quat &a, const Quat &b, float t);

// A 4x4 matrix with helpers for 2D transformations. Unlike LOVE's Transform
// this is a plain value.
class FERVOR_API Transform
{
public:
	// Creates an identity transform.
	Transform();
	Transform(float x, float y, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);

	// Creates a transform in three dimensions that scales first and moves last.
	Transform(Vec3 position, const Quat &rotation, Vec3 scale = {1, 1, 1});

	// Creates a transform from 16 elements.
	static Transform fromMatrix(const float *elements, MatrixLayout layout = MatrixLayout::RowMajor);

	Transform inverse() const;
	bool isAffine2DTransform() const;

	// These modify the transform and return it.
	Transform &apply(const Transform &other);
	Transform &translate(float x, float y);
	Transform &rotate(float angle);
	Transform &scale(float sx, float sy = SAME_SCALE);
	Transform &shear(float kx, float ky);
	Transform &reset();

	Transform operator*(const Transform &other) const;
	bool operator==(const Transform &other) const;
	bool operator!=(const Transform &other) const { return !(*this == other); }

	Vec2 transformPoint(Vec2 point) const;
	Vec2 inverseTransformPoint(Vec2 point) const;

	// Returns the 16 elements in column-major order.
	const float *getElements() const { return elements; }

	// Returns the element at a row and column.
	float operator()(int row, int column) const { return elements[column * 4 + row]; }

private:
	float elements[16];
};

class FERVOR_API BezierCurve : public Object
{
public:
	int getDegree() const;
	BezierCurve getDerivative() const;

	// Negative indices count from the end, so -1 is the last control point.
	Vec2 getControlPoint(int index) const;
	void setControlPoint(int index, Vec2 point);
	// Inserts a point before the one at the index. Using the number of points as
	// the index adds it to the end.
	void insertControlPoint(Vec2 point, int index = -1);
	void removeControlPoint(int index);
	int getControlPointCount() const;

	void translate(Vec2 offset);
	void rotate(double angle, Vec2 origin = {});
	void scale(double scale, Vec2 origin = {});

	Vec2 evaluate(double t) const;
	BezierCurve getSegment(double start, double end) const;
	std::vector<Vec2> render(int accuracy = 5) const;
	std::vector<Vec2> renderSegment(double start, double end, int accuracy = 5) const;
};

class FERVOR_API RandomGenerator : public Object
{
public:
	// Returns a number in [0, 1).
	double random();
	// Returns an integer in [0, max).
	int random(int max);
	// Returns an integer in [min, max).
	int random(int min, int max);
	double randomNormal(double stddev = 1, double mean = 0);

	void setSeed(uint64_t seed);
	uint64_t getSeed() const;
	void setState(const std::string &state);
	std::string getState() const;
};

struct Triangle
{
	Vec2 a, b, c;
};

FERVOR_API BezierCurve newBezierCurve(const std::vector<Vec2> &points);
FERVOR_API RandomGenerator newRandomGenerator();
FERVOR_API RandomGenerator newRandomGenerator(uint64_t seed);

// These use a global generator that is seeded at startup.
FERVOR_API double random();
FERVOR_API int random(int max);
FERVOR_API int random(int min, int max);
FERVOR_API double randomNormal(double stddev = 1, double mean = 0);
FERVOR_API void setRandomSeed(uint64_t seed);
FERVOR_API uint64_t getRandomSeed();
FERVOR_API void setRandomState(const std::string &state);
FERVOR_API std::string getRandomState();

FERVOR_API std::vector<Triangle> triangulate(const std::vector<Vec2> &polygon);
FERVOR_API bool isConvex(const std::vector<Vec2> &polygon);

// Colors are converted component by component and keep their alpha.
FERVOR_API float gammaToLinear(float c);
FERVOR_API Color gammaToLinear(const Color &color);
FERVOR_API float linearToGamma(float c);
FERVOR_API Color linearToGamma(const Color &color);

struct ByteColor
{
	uint8_t r = 255, g = 255, b = 255, a = 255;
};

FERVOR_API ByteColor colorToBytes(const Color &color);
FERVOR_API Color colorFromBytes(int r, int g, int b, int a = 255);

// Noise values are in the range [0, 1].
FERVOR_API double perlinNoise(double x);
FERVOR_API double perlinNoise(double x, double y);
FERVOR_API double perlinNoise(double x, double y, double z);
FERVOR_API double perlinNoise(double x, double y, double z, double w);
FERVOR_API double simplexNoise(double x);
FERVOR_API double simplexNoise(double x, double y);
FERVOR_API double simplexNoise(double x, double y, double z);
FERVOR_API double simplexNoise(double x, double y, double z, double w);

}
}
