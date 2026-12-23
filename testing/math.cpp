#include "test.h"

static const float PI = 3.14159265f;

TEST(math, BezierCurve)
{
	math::BezierCurve curve = math::newBezierCurve({{1, 1}, {2, 2}, {3, 1}});
	CHECK_EQ(curve.getDegree(), 2);
	CHECK_EQ(curve.getControlPointCount(), 3);
	CHECK_EQ(curve.evaluate(0.5), (Vec2{2, 1.5f}));
	CHECK_EQ(curve.getControlPoint(0), (Vec2{1, 1}));
	CHECK_EQ(curve.getControlPoint(-1), (Vec2{3, 1}));
	curve.insertControlPoint({4, 1}, curve.getControlPointCount());
	CHECK_EQ(curve.getControlPoint(3), (Vec2{4, 1}));
	curve.setControlPoint(1, {3, 2});
	CHECK_EQ(curve.getControlPoint(1), (Vec2{3, 2}));
	curve.removeControlPoint(1);
	CHECK_EQ(curve.getControlPoint(1), (Vec2{3, 1}));
	curve.translate({1, 2});
	CHECK_EQ(curve.getControlPoint(0), (Vec2{2, 3}));
	curve.scale(2);
	CHECK_EQ(curve.getControlPoint(0), (Vec2{4, 6}));
	CHECK_EQ(curve.getDerivative().getDegree(), 1);
	CHECK(curve.render().size() > 3);
	CHECK(curve.renderSegment(0, 0.5).size() > 1);
	CHECK_EQ(curve.getSegment(0, 1).getDegree(), 2);
}

TEST(math, RandomGenerator)
{
	math::RandomGenerator a = math::newRandomGenerator(3418323524);
	math::RandomGenerator b = math::newRandomGenerator(3418323524);
	CHECK_EQ(a.getSeed(), 3418323524u);
	std::string state = a.getState();
	double first = a.random();
	CHECK_EQ(first, b.random());
	a.setState(state);
	CHECK_EQ(a.random(), first);

	bool seen[3] = {};
	for (int i = 0; i < 1000; i++)
	{
		int value = a.random(3);
		CHECK(value >= 0 && value < 3);
		seen[value] = true;
		int ranged = a.random(-5, 5);
		CHECK(ranged >= -5 && ranged < 5);
	}
	CHECK(seen[0] && seen[1] && seen[2]);
	CHECK_THROWS(a.random(0));
	CHECK_NEAR(a.randomNormal(0.001, 10), 10, 1);
}

TEST(math, globalRandom)
{
	math::setRandomSeed(9001);
	CHECK_EQ(math::getRandomSeed(), 9001u);
	double value = math::random();
	CHECK(value >= 0 && value < 1);
	std::string state = math::getRandomState();
	int next = math::random(1000);
	math::setRandomState(state);
	CHECK_EQ(math::random(1000), next);
}

TEST(math, Transform)
{
	math::Transform t;
	CHECK(t.isAffine2DTransform());
	t.translate(10, 8).scale(2, 3).rotate(PI / 2).shear(1, 2);
	Vec2 p = t.transformPoint({1, 1});
	CHECK_NEAR(p.x, 4, 0.001);
	CHECK_NEAR(p.y, 14, 0.001);
	CHECK_NEAR(t.inverseTransformPoint(p).x, 1, 0.001);
	CHECK_NEAR(t.inverse().transformPoint(p).y, 1, 0.001);
	CHECK(t.reset() == math::Transform());

	math::Transform uniform(1, 2, 0, 3);
	CHECK_EQ(uniform.transformPoint({1, 1}), (Vec2{4, 5}));
	math::Transform offset(0, 0, 0, 2, 2, 5, 5);
	CHECK_EQ(offset.transformPoint({5, 5}), (Vec2{0, 0}));
	CHECK((math::Transform(3, 0) * math::Transform(0, 4)) == math::Transform(3, 4));

	const float rows[16] = {1, 0, 0, 7, 0, 1, 0, 8, 0, 0, 1, 0, 0, 0, 0, 1};
	math::Transform matrix = math::Transform::fromMatrix(rows);
	CHECK_EQ(matrix(0, 3), 7.0f);
	CHECK(matrix == math::Transform(7, 8));
	CHECK(math::Transform::fromMatrix(matrix.getElements(), math::MatrixLayout::ColumnMajor) == matrix);
}

TEST(math, colors)
{
	math::ByteColor bytes = math::colorToBytes({1, 0.5f, 0, 2});
	CHECK_EQ((int) bytes.r, 255);
	CHECK_EQ((int) bytes.g, 128);
	CHECK_EQ((int) bytes.a, 255);
	CHECK_EQ(math::colorFromBytes(255, 51, 0), (Color(1, 0.2f, 0, 1)));
	CHECK_NEAR(math::gammaToLinear(0.5f), 0.214, 0.001);
	CHECK_NEAR(math::linearToGamma(math::gammaToLinear(0.3f)), 0.3, 0.001);
	CHECK_EQ(math::gammaToLinear(Color(1, 0, 1, 0.5f)).a, 0.5f);
}

TEST(math, polygons)
{
	CHECK(math::isConvex({{0, 0}, {1, 0}, {1, 1}, {0, 1}}));
	std::vector<Vec2> arrow = {{0, 0}, {5, 5}, {0, 10}, {2, 5}};
	CHECK(!math::isConvex(arrow));
	CHECK_EQ(math::triangulate(arrow).size(), 2u);
	CHECK_EQ(math::triangulate({{0, 0}, {1, 0}, {1, 1}}).size(), 1u);
	CHECK_THROWS(math::triangulate({{0, 0}, {1, 0}}));
}

TEST(math, noise)
{
	CHECK_NEAR(math::perlinNoise(100), 0.5, 0.001);
	CHECK_NEAR(math::perlinNoise(1, 10), 0.5, 0.001);
	CHECK_NEAR(math::perlinNoise(1043, 31.123, 999), 0.563, 0.001);
	CHECK_NEAR(math::perlinNoise(99.222, 10067, 8, 1843), 0.525, 0.005);
	CHECK_NEAR(math::simplexNoise(1, 10), 0.475, 0.005);
	CHECK_NEAR(math::simplexNoise(1043, 31.123, 999), 0.265, 0.005);
	CHECK_NEAR(math::simplexNoise(99.222, 10067, 8, 1843), 0.535, 0.005);
}

static void checkVector(Vec3 actual, Vec3 expected, int line)
{
	check(math::length(actual - expected) < 0.0001f, describe(actual) + " is close to " + describe(expected), __FILE__, line);
}

TEST(math, rotations)
{
	CHECK_EQ(math::dot({1, 2, 3}, {4, 5, 6}), 32);
	CHECK_EQ(math::cross({1, 0, 0}, {0, 1, 0}), (Vec3{0, 0, 1}));
	CHECK_EQ(math::length({3, 4, 0}), 5);
	CHECK_EQ(math::normalize({}), (Vec3{}));

	// Rotations are combined from right to left.
	Quat x = math::rotation({1, 0, 0}, PI / 2), y = math::rotation({0, 5, 0}, PI / 2);
	checkVector(x * Vec3{0, 1, 0}, {0, 0, 1}, __LINE__);
	checkVector(y * Vec3{0, 0, 1}, {1, 0, 0}, __LINE__);
	checkVector((y * x) * Vec3{0, 1, 0}, {1, 0, 0}, __LINE__);
	checkVector(x.inverse() * (x * Vec3{1, 2, 3}), {1, 2, 3}, __LINE__);

	for (Vec3 forward : {Vec3{0, 0, -1}, Vec3{0, 0, 1}, Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{1, 2, 3}, Vec3{-3, -1, 2}, Vec3{0, 1, 0}, Vec3{0, -2, 0}})
	{
		Quat q = math::lookRotation(forward);
		checkVector(q * Vec3{0, 0, -1}, math::normalize(forward), __LINE__);
		CHECK((q * Vec3{0, 1, 0}).y > -0.0001f);
		CHECK_NEAR((q * Vec3{1, 0, 0}).y, 0, 0.0001);
	}
	CHECK_EQ(math::lookRotation({}), Quat());

	checkVector(math::slerp({}, x, 0.5f) * Vec3{0, 1, 0}, math::normalize({0, 1, 1}), __LINE__);
	checkVector(math::slerp(x, {-x.x, -x.y, -x.z, -x.w}, 0.5f) * Vec3{0, 1, 0}, {0, 0, 1}, __LINE__);

	math::Transform transform({1, 2, 3}, y, {2, 2, 2});
	CHECK_NEAR(transform(0, 2), 2, 0.0001);
	CHECK_NEAR(transform(2, 0), -2, 0.0001);
	CHECK_EQ(transform(1, 3), 2);
	CHECK_EQ(transform(3, 3), 1);
}
