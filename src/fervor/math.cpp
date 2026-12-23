#include "internal.h"

#include "math/BezierCurve.h"
#include "math/MathModule.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace fervor
{
namespace math
{

using LoveCurve = love::math::BezierCurve;
using LoveGenerator = love::math::RandomGenerator;

static love::math::Math *instance()
{
	return getModule<love::math::Math>(love::Module::M_MATH, "math");
}

static Transform fromMatrix(const love::Matrix4 &matrix)
{
	return Transform::fromMatrix(matrix.getElements(), MatrixLayout::ColumnMajor);
}

float dot(Vec3 a, Vec3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(Vec3 a, Vec3 b)
{
	return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float length(Vec3 v)
{
	return std::sqrt(dot(v, v));
}

Vec3 normalize(Vec3 v)
{
	float l = length(v);
	return l > 0 ? v / l : v;
}

static Quat normalize(const Quat &q)
{
	float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
	return l > 0 ? Quat{q.x / l, q.y / l, q.z / l, q.w / l} : Quat();
}

Quat rotation(Vec3 axis, float angle)
{
	Vec3 v = normalize(axis) * std::sin(angle / 2);
	return normalize(Quat{v.x, v.y, v.z, std::cos(angle / 2)});
}

Quat lookRotation(Vec3 forward, Vec3 up)
{
	Vec3 z = normalize(-forward);
	Vec3 x = normalize(cross(up, z));
	if (z == Vec3())
		return {};
	// Any direction to the side works when looking straight up or down.
	if (length(x) < 0.5f)
		x = normalize(cross(std::abs(z.x) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}, z));
	Vec3 y = cross(z, x);

	// The largest component is calculated first, which is the most accurate.
	float trace = x.x + y.y + z.z;
	Quat q;
	if (trace > 0)
		q = {y.z - z.y, z.x - x.z, x.y - y.x, 1 + trace};
	else if (x.x > y.y && x.x > z.z)
		q = {1 + x.x - y.y - z.z, x.y + y.x, z.x + x.z, y.z - z.y};
	else if (y.y > z.z)
		q = {x.y + y.x, 1 + y.y - x.x - z.z, y.z + z.y, z.x - x.z};
	else
		q = {z.x + x.z, y.z + z.y, 1 + z.z - x.x - y.y, x.y - y.x};
	return normalize(q);
}

Quat slerp(const Quat &a, const Quat &b, float t)
{
	float cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
	// The opposite quaternion is the same rotation, and one of them is closer.
	float sign = cosine < 0 ? -1.0f : 1.0f;
	cosine = std::min(cosine * sign, 1.0f);
	float from = 1 - t, to = t;
	if (cosine < 0.9995f)
	{
		float angle = std::acos(cosine);
		from = std::sin((1 - t) * angle) / std::sin(angle);
		to = std::sin(t * angle) / std::sin(angle);
	}
	to *= sign;
	return normalize(Quat{a.x * from + b.x * to, a.y * from + b.y * to, a.z * from + b.z * to, a.w * from + b.w * to});
}

Transform::Transform()
{
	std::memcpy(elements, love::Matrix4().getElements(), sizeof(elements));
}

Transform::Transform(float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	love::Matrix4 matrix(x, y, angle, sx, std::isnan(sy) ? sx : sy, ox, oy, kx, ky);
	std::memcpy(elements, matrix.getElements(), sizeof(elements));
}

Transform::Transform(Vec3 position, const Quat &rotation, Vec3 scale)
{
	Vec3 columns[] = {rotation * Vec3{scale.x, 0, 0}, rotation * Vec3{0, scale.y, 0}, rotation * Vec3{0, 0, scale.z}, position};
	for (int column = 0; column < 4; column++)
	{
		elements[column * 4] = columns[column].x;
		elements[column * 4 + 1] = columns[column].y;
		elements[column * 4 + 2] = columns[column].z;
		elements[column * 4 + 3] = column == 3 ? 1.0f : 0.0f;
	}
}

Transform Transform::fromMatrix(const float *elements, MatrixLayout layout)
{
	Transform t;
	for (int column = 0; column < 4; column++)
	{
		for (int row = 0; row < 4; row++)
			t.elements[column * 4 + row] = elements[layout == MatrixLayout::RowMajor ? row * 4 + column : column * 4 + row];
	}
	return t;
}

Transform Transform::inverse() const
{
	return math::fromMatrix(toLove(*this).inverse());
}

bool Transform::isAffine2DTransform() const
{
	return toLove(*this).isAffine2DTransform();
}

Transform &Transform::apply(const Transform &other)
{
	return *this = *this * other;
}

Transform &Transform::translate(float x, float y)
{
	return apply(Transform(x, y));
}

Transform &Transform::rotate(float angle)
{
	return apply(Transform(0, 0, angle));
}

Transform &Transform::scale(float sx, float sy)
{
	return apply(Transform(0, 0, 0, sx, sy));
}

Transform &Transform::shear(float kx, float ky)
{
	love::Matrix4 matrix = toLove(*this);
	matrix.shear(kx, ky);
	return *this = math::fromMatrix(matrix);
}

Transform &Transform::reset()
{
	return *this = Transform();
}

Transform Transform::operator*(const Transform &other) const
{
	return math::fromMatrix(toLove(*this) * toLove(other));
}

bool Transform::operator==(const Transform &other) const
{
	return std::equal(elements, elements + 16, other.elements);
}

Vec2 Transform::transformPoint(Vec2 point) const
{
	love::Vector2 v = toLove(point);
	toLove(*this).transformXY(&v, &v, 1);
	return fromLove(v);
}

Vec2 Transform::inverseTransformPoint(Vec2 point) const
{
	return inverse().transformPoint(point);
}

static LoveCurve *curve(const BezierCurve &curve)
{
	return get<LoveCurve>(curve);
}

int BezierCurve::getDegree() const
{
	return (int) curve(*this)->getDegree();
}

BezierCurve BezierCurve::getDerivative() const
{
	return adopt<BezierCurve>(new LoveCurve(curve(*this)->getDerivative()));
}

Vec2 BezierCurve::getControlPoint(int index) const
{
	return fromLove(curve(*this)->getControlPoint(index));
}

void BezierCurve::setControlPoint(int index, Vec2 point)
{
	curve(*this)->setControlPoint(index, toLove(point));
}

void BezierCurve::insertControlPoint(Vec2 point, int index)
{
	curve(*this)->insertControlPoint(toLove(point), index);
}

void BezierCurve::removeControlPoint(int index)
{
	curve(*this)->removeControlPoint(index);
}

int BezierCurve::getControlPointCount() const
{
	return (int) curve(*this)->getControlPointCount();
}

void BezierCurve::translate(Vec2 offset)
{
	curve(*this)->translate(toLove(offset));
}

void BezierCurve::rotate(double angle, Vec2 origin)
{
	curve(*this)->rotate(angle, toLove(origin));
}

void BezierCurve::scale(double scale, Vec2 origin)
{
	curve(*this)->scale(scale, toLove(origin));
}

Vec2 BezierCurve::evaluate(double t) const
{
	return fromLove(curve(*this)->evaluate(t));
}

BezierCurve BezierCurve::getSegment(double start, double end) const
{
	return adopt<BezierCurve>(curve(*this)->getSegment(start, end));
}

std::vector<Vec2> BezierCurve::render(int accuracy) const
{
	return fromLove(curve(*this)->render(accuracy));
}

std::vector<Vec2> BezierCurve::renderSegment(double start, double end, int accuracy) const
{
	return fromLove(curve(*this)->renderSegment(start, end, accuracy));
}

static LoveGenerator *generator(const RandomGenerator &generator)
{
	return get<LoveGenerator>(generator);
}

static int randomInteger(LoveGenerator *generator, int min, int max)
{
	if (max <= min)
		throw love::Exception("The range for a random integer must not be empty.");
	return (int) (min + (int64_t) std::floor(generator->random() * ((double) max - min)));
}

static LoveGenerator::Seed toSeed(uint64_t seed)
{
	LoveGenerator::Seed s;
	s.b64 = seed;
	return s;
}

double RandomGenerator::random()
{
	return generator(*this)->random();
}

int RandomGenerator::random(int max)
{
	return randomInteger(generator(*this), 0, max);
}

int RandomGenerator::random(int min, int max)
{
	return randomInteger(generator(*this), min, max);
}

double RandomGenerator::randomNormal(double stddev, double mean)
{
	return generator(*this)->randomNormal(stddev) + mean;
}

void RandomGenerator::setSeed(uint64_t seed)
{
	generator(*this)->setSeed(toSeed(seed));
}

uint64_t RandomGenerator::getSeed() const
{
	return generator(*this)->getSeed().b64;
}

void RandomGenerator::setState(const std::string &state)
{
	generator(*this)->setState(state);
}

std::string RandomGenerator::getState() const
{
	return generator(*this)->getState();
}

BezierCurve newBezierCurve(const std::vector<Vec2> &points)
{
	return adopt<BezierCurve>(new LoveCurve(toLove(points)));
}

RandomGenerator newRandomGenerator()
{
	return adopt<RandomGenerator>(new LoveGenerator());
}

RandomGenerator newRandomGenerator(uint64_t seed)
{
	RandomGenerator generator = newRandomGenerator();
	generator.setSeed(seed);
	return generator;
}

static RandomGenerator global()
{
	return wrap<RandomGenerator>(instance()->getRandomGenerator());
}

double random() { return global().random(); }
int random(int max) { return global().random(max); }
int random(int min, int max) { return global().random(min, max); }
double randomNormal(double stddev, double mean) { return global().randomNormal(stddev, mean); }
void setRandomSeed(uint64_t seed) { global().setSeed(seed); }
uint64_t getRandomSeed() { return global().getSeed(); }
void setRandomState(const std::string &state) { global().setState(state); }
std::string getRandomState() { return global().getState(); }

std::vector<Triangle> triangulate(const std::vector<Vec2> &polygon)
{
	if (polygon.size() < 3)
		throw love::Exception("Need at least 3 vertices to triangulate.");
	if (polygon.size() == 3)
		return {{polygon[0], polygon[1], polygon[2]}};

	std::vector<Triangle> triangles;
	for (const auto &t : love::math::triangulate(toLove(polygon)))
		triangles.push_back({fromLove(t.a), fromLove(t.b), fromLove(t.c)});
	return triangles;
}

bool isConvex(const std::vector<Vec2> &polygon)
{
	return love::math::isConvex(toLove(polygon));
}

static float clamp01(float value)
{
	return std::min(std::max(value, 0.0f), 1.0f);
}

float gammaToLinear(float c)
{
	return love::math::gammaToLinear(clamp01(c));
}

Color gammaToLinear(const Color &color)
{
	return Color(gammaToLinear(color.r), gammaToLinear(color.g), gammaToLinear(color.b), color.a);
}

float linearToGamma(float c)
{
	return love::math::linearToGamma(clamp01(c));
}

Color linearToGamma(const Color &color)
{
	return Color(linearToGamma(color.r), linearToGamma(color.g), linearToGamma(color.b), color.a);
}

ByteColor colorToBytes(const Color &color)
{
	auto toByte = [](float c) { return (uint8_t) std::floor(clamp01(c) * 255 + 0.5f); };
	return {toByte(color.r), toByte(color.g), toByte(color.b), toByte(color.a)};
}

Color colorFromBytes(int r, int g, int b, int a)
{
	auto fromByte = [](int c) { return clamp01(c / 255.0f); };
	return Color(fromByte(r), fromByte(g), fromByte(b), fromByte(a));
}

double perlinNoise(double x) { return love::math::perlinNoise1(x); }
double perlinNoise(double x, double y) { return love::math::perlinNoise2(x, y); }
double perlinNoise(double x, double y, double z) { return love::math::perlinNoise3(x, y, z); }
double perlinNoise(double x, double y, double z, double w) { return love::math::perlinNoise4(x, y, z, w); }
double simplexNoise(double x) { return love::math::simplexNoise1(x); }
double simplexNoise(double x, double y) { return love::math::simplexNoise2(x, y); }
double simplexNoise(double x, double y, double z) { return love::math::simplexNoise3(x, y, z); }
double simplexNoise(double x, double y, double z, double w) { return love::math::simplexNoise4(x, y, z, w); }

}
}
