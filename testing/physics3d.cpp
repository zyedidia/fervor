#include "test.h"

#include <algorithm>
#include <memory>

using namespace physics3d;
using physics3d::BodyType;
using physics3d::Shape;

static const float PI = 3.14159265f;
static const double DT = 1 / 60.0;

static void checkNear(Vec3 actual, Vec3 expected, float tolerance, int line)
{
	check(math::length(actual - expected) <= tolerance, describe(actual) + " is close to " + describe(expected), __FILE__, line);
}

#define CHECK_VEC(ACTUAL, EXPECTED, TOLERANCE) checkNear(ACTUAL, EXPECTED, TOLERANCE, __LINE__)

static void run(World world, double time)
{
	for (int i = 0; i < std::lround(time / DT); i++)
		world.update(DT);
}

// Creates a floor with its surface at 0.
static physics3d::Body newFloor(const World &world)
{
	return physics3d::newBody(world, newBoxShape({100, 1, 100}), BodyType::Static, {0, -0.5f, 0});
}

static World newEmptySpace()
{
	WorldSettings settings;
	settings.gravity = {};
	return physics3d::newWorld(settings);
}

static physics3d::Body newBall(const World &world, Vec3 position, Vec3 velocity = {})
{
	BodySettings settings;
	settings.position = position;
	settings.linearVelocity = velocity;
	settings.linearDamping = settings.angularDamping = 0;
	return physics3d::newBody(world, newSphereShape(0.5f), settings);
}

TEST(physics3d, shapes)
{
	Shape sphere = newSphereShape(2, 500);
	CHECK_EQ(sphere.getType(), physics3d::ShapeType::Sphere);
	CHECK_NEAR(sphere.getVolume(), 4 / 3.0 * PI * 8, 0.01);
	CHECK_NEAR(sphere.getMass(), sphere.getVolume() * 500, 1);
	Shape box = newBoxShape({1, 2, 3});
	CHECK_NEAR(box.getMass(), 6000, 0.1);
	CHECK_VEC(box.getBoundingBox().max, (Vec3{0.5f, 1, 1.5f}), 0.001f);
	CHECK_NEAR(newCapsuleShape(0.5f, 3).getBoundingBox().max.y, 1.5, 0.001);
	CHECK_NEAR(newCylinderShape(1, 2).getVolume(), 2 * PI, 0.01);

	Shape hull = newConvexHullShape({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.1f, 0.1f, 0.1f}});
	CHECK_NEAR(hull.getVolume(), 1 / 6.0, 0.001);
	CHECK_VEC(hull.getBoundingBox().min, (Vec3{}), 0.001f);
	CHECK_VEC(hull.getBoundingBox().max, (Vec3{1, 1, 1}), 0.001f);

	Shape compound = newCompoundShape({{box, {5, 0, 0}, {}}, {box, {-5, 0, 0}, math::rotation({0, 0, 1}, PI / 2)}});
	CHECK_NEAR(compound.getMass(), 12000, 0.1);
	CHECK_VEC(compound.getBoundingBox().max, (Vec3{5.5f, 1, 1.5f}), 0.001f);
	CHECK_VEC(compound.getBoundingBox().min, (Vec3{-6, -1, -1.5f}), 0.001f);

	// Triangles face outward.
	for (const Shape &shape : {sphere, box, hull, compound, newCompoundShape({{hull, {1, 2, 3}, {}}}), newCapsuleShape(0.5f, 3), newCylinderShape(1, 2)})
	{
		std::vector<Vec3> triangles = shape.getTriangles();
		CHECK(triangles.size() >= 12 && triangles.size() % 3 == 0);
		float volume = 0;
		for (size_t i = 0; i < triangles.size(); i += 3)
			volume += math::dot(triangles[i], math::cross(triangles[i + 1], triangles[i + 2])) / 6;
		CHECK(volume > shape.getVolume() * 0.85f && volume < shape.getVolume() * 1.01f);
	}

	Shape mesh = newMeshShape({{0, 0, 0}, {0, 0, 1}, {1, 0, 0}}, {0, 1, 2});
	CHECK_EQ(mesh.getTriangles().size(), 3u);
	CHECK_EQ(mesh.getMass(), 0);

	CHECK_THROWS(newSphereShape(0));
	CHECK_THROWS(newSphereShape(NAN));
	CHECK_THROWS(newBoxShape({1, -1, 1}));
	CHECK_THROWS(newBoxShape({1, 1, 1}, 0));
	CHECK_THROWS(newCapsuleShape(1, 2));
	CHECK_THROWS(newConvexHullShape({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}));
	CHECK_THROWS(newConvexHullShape({{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {3, 0, 0}}));
	CHECK_THROWS(newConvexHullShape({{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}}));
	CHECK_THROWS(newSphereShape(1e-20f));
	CHECK_THROWS(newCompoundShape({}));
	CHECK_THROWS(newCompoundShape({{Shape(), {}, {}}}));
	CHECK_THROWS(newMeshShape({{0, 0, 0}, {0, 0, 1}, {1, 0, 0}}, {0, 1, 3}));
	CHECK_THROWS(newMeshShape({{0, 0, 0}, {0, 0, 1}, {1, 0, 0}}, {0, 1}));
	CHECK_THROWS(newHeightFieldShape({0, 0, 0, 0, 0}));
	physics3d::ShapeType type;
	CHECK(fromString("heightfield", type) && type == physics3d::ShapeType::HeightField);
	CHECK_EQ(std::string(toString(physics3d::ShapeType::Sphere)), "sphere");
}

TEST(physics3d, motion)
{
	World world = physics3d::newWorld();
	physics3d::Body ball = newBall(world, {0, 100, 0}, {3, 0, 0});
	run(world, 2);
	CHECK_NEAR(ball.getPosition().x, 6, 0.01);
	CHECK_NEAR(ball.getPosition().y, 100 - 9.81 * 4 / 2, 0.4);
	CHECK_NEAR(ball.getLinearVelocity().y, -9.81 * 2, 0.01);
	ball.setGravityScale(0);
	ball.setLinearVelocity({});
	float mass = ball.getMass();
	CHECK_NEAR(mass, 1000 * PI / 6, 0.1);
	ball.applyLinearImpulse({mass * 2, 0, 0});
	CHECK_VEC(ball.getLinearVelocity(), (Vec3{2, 0, 0}), 0.001f);
	ball.applyForce({0, 0, mass * 60});
	world.update(DT);
	CHECK_VEC(ball.getLinearVelocity(), (Vec3{2, 0, 1}), 0.001f);

	// An impulse at the side rotates the body as well.
	ball.setLinearVelocity({});
	ball.applyLinearImpulse({0, mass, 0}, ball.getPosition() + Vec3{0.5f, 0, 0});
	CHECK_VEC(ball.getLinearVelocity(), (Vec3{0, 1, 0}), 0.001f);
	CHECK_VEC(ball.getAngularVelocity(), (Vec3{0, 0, 5}), 0.01f);
	CHECK_VEC(ball.getVelocityAt(ball.getPosition() + Vec3{0.5f, 0, 0}), (Vec3{0, 3.5f, 0}), 0.01f);

	ball.setPosition({1, 2, 3});
	ball.setRotation(math::rotation({0, 1, 0}, PI / 2));
	CHECK_VEC(ball.getWorldPoint({1, 0, 0}), (Vec3{1, 2, 2}), 0.001f);
	CHECK_VEC(ball.getLocalPoint({1, 2, 2}), (Vec3{1, 0, 0}), 0.001f);
	CHECK_NEAR(ball.getTransform()(2, 3), 3, 0.001);
	CHECK_NEAR(ball.getTransform()(2, 0), -1, 0.001);

	// Changing the shape does not move a joint.
	physics3d::Body pinned = physics3d::newBody(world, newBoxShape({1, 1, 1}), BodyType::Dynamic, {200, 0, 0});
	newFixedJoint({}, pinned);
	pinned.setShape(newCompoundShape({{newBoxShape({1, 1, 1}), {1, 0, 0}, {}}}));
	run(world, 0.5);
	CHECK_VEC(pinned.getPosition(), (Vec3{200, 0, 0}), 0.01f);

	// Kinematic bodies arrive at their target.
	physics3d::Body platform = physics3d::newBody(world, newBoxShape({1, 1, 1}), BodyType::Kinematic, {50, 0, 0});
	platform.moveTo({50, 1, 0}, math::rotation({0, 1, 0}, 0.1f), DT);
	world.update(DT);
	CHECK_VEC(platform.getPosition(), (Vec3{50, 1, 0}), 0.001f);
	CHECK_NEAR(platform.getRotation().y, std::sin(0.05), 0.001);
	CHECK_THROWS(ball.moveTo({}, {}, DT));

	CHECK_THROWS(world.update(-1));
	CHECK_THROWS(world.update(NAN));
	CHECK_THROWS(world.update(DT, -1));
	CHECK_THROWS(world.update(100 * DT, 100));
	world.update(50 * DT, 50);
	world.update(0);
	CHECK_THROWS(ball.setPosition({NAN, 0, 0}));
	CHECK_THROWS(ball.setRotation({0, 0, 0, 0}));
	CHECK_THROWS(ball.applyForce({INFINITY, 0, 0}));
}

TEST(physics3d, bodyProperties)
{
	World world = physics3d::newWorld();
	Shape box = newBoxShape({1, 1, 1});
	physics3d::Body body = physics3d::newBody(world, box);
	CHECK_EQ(body.getType(), BodyType::Dynamic);
	CHECK(body.getShape() == box);
	CHECK(body.getWorld() == world);
	CHECK(!body.getCharacter());
	CHECK_NEAR(body.getMass(), 1000, 0.1);
	body.setMass(5);
	CHECK_EQ(body.getMass(), 5);
	body.setShape(newBoxShape({2, 2, 2}));
	CHECK_EQ(body.getMass(), 5);
	body.applyLinearImpulse({5, 0, 0});
	CHECK_VEC(body.getLinearVelocity(), (Vec3{1, 0, 0}), 0.001f);
	body.setFriction(0.7f);
	body.setRestitution(0.3f);
	body.setLinearDamping(0.1f);
	body.setAngularDamping(0.2f);
	body.setGravityScale(0.5f);
	body.setBullet(true);
	body.setSensor(true);
	body.setSleepingAllowed(false);
	body.setFilterData({3, 5, -2});
	body.setUserData(std::string("data"));
	CHECK_EQ(body.getFriction(), 0.7f);
	CHECK_EQ(body.getRestitution(), 0.3f);
	CHECK_EQ(body.getLinearDamping(), 0.1f);
	CHECK_EQ(body.getAngularDamping(), 0.2f);
	CHECK_EQ(body.getGravityScale(), 0.5f);
	CHECK(body.isBullet() && body.isSensor() && !body.isSleepingAllowed());
	FilterData filter = body.getFilterData();
	CHECK(filter.categories == 3 && filter.collidesWith == 5 && filter.group == -2);
	CHECK_EQ(std::any_cast<std::string>(body.getUserData()), "data");

	// The settings stay the same for every type.
	for (BodyType type : {BodyType::Static, BodyType::Kinematic, BodyType::Dynamic})
	{
		body.setType(type);
		CHECK_EQ(body.getType(), type);
		CHECK_EQ(body.getFilterData().group, -2);
		CHECK_EQ(body.getGravityScale(), 0.5f);
		CHECK_EQ(body.getMass(), 5);
		world.update(DT);
	}

	// Locked axes keep a body in a plane.
	body.setSensor(false);
	body.setLinearVelocity({1, 1, 1});
	body.setAngularVelocity({1, 1, 1});
	body.setLockedAxes({false, false, true}, {true, true, false});
	CHECK(body.getLockedPosition() == (Axes{false, false, true}));
	Vec3 before = body.getPosition();
	run(world, 0.5);
	CHECK_EQ(body.getPosition().z, before.z);
	CHECK(body.getPosition().x > before.x);
	CHECK_VEC((body.getRotation() * Vec3{0, 0, 1}), (Vec3{0, 0, 1}), 0.001f);
	CHECK_THROWS(body.setLockedAxes({true, true, true}, {true, true, true}));

	Shape mesh = newMeshShape({{0, 0, 0}, {0, 0, 1}, {1, 0, 0}}, {0, 1, 2});
	CHECK_THROWS(physics3d::newBody(world, mesh));
	CHECK_THROWS(body.setShape(mesh));
	physics3d::Body ground = physics3d::newBody(world, mesh, BodyType::Static, {});
	CHECK_THROWS(ground.setType(BodyType::Dynamic));
	ground.setType(BodyType::Kinematic);
	ground.setLinearVelocity({1, 0, 0});
	run(world, 1);
	CHECK_NEAR(ground.getPosition().x, 1, 0.1);
	CHECK_THROWS(body.setMass(0));
	CHECK_THROWS(body.setFriction(-1));
	CHECK_THROWS(physics3d::newBody(world, Shape()));
}

TEST(physics3d, collisions)
{
	World world = physics3d::newWorld();
	newFloor(world);

	// A box comes to rest and a ball bounces.
	physics3d::Body box = physics3d::newBody(world, newBoxShape({1, 1, 1}), BodyType::Dynamic, {0, 3, 0});
	physics3d::Body ball = newBall(world, {5, 2.5f, 0});
	ball.setRestitution(1);
	float highest = 0;
	for (int i = 0; i < 180; i++)
	{
		world.update(DT);
		if (i > 60)
			highest = std::max(highest, ball.getPosition().y);
	}
	CHECK_NEAR(box.getPosition().y, 0.5, 0.03);
	CHECK(highest > 2.2f && highest < 2.6f);

	// Friction decides whether a box slides down a slope.
	for (float friction : {0.1f, 1.0f})
	{
		Quat slope = math::rotation({0, 0, 1}, -0.4f);
		BodySettings settings;
		settings.friction = friction;
		settings.rotation = slope;
		settings.position = {0, 20, 0};
		settings.type = BodyType::Static;
		physics3d::newBody(world, newBoxShape({20, 1, 5}), settings);
		settings.type = BodyType::Dynamic;
		settings.position = Vec3{0, 20, 0} + slope * Vec3{0, 1, 0};
		physics3d::Body slider = physics3d::newBody(world, newBoxShape({1, 1, 1}), settings);
		run(world, 1);
		CHECK((slider.getPosition().x > 1) == (friction < 0.5f));
		for (physics3d::Body body : world.getBodies())
		{
			if (body.getPosition().y > 10)
				body.destroy();
		}
	}

	// Bullets do not pass through thin walls.
	for (bool bullet : {false, true})
	{
		physics3d::Body wall = physics3d::newBody(world, newBoxShape({0.05f, 5, 5}), BodyType::Static, {20, 50, 0});
		physics3d::Body fast = newBall(world, {10.3f, 50, 0}, {400, 0, 0});
		fast.setBullet(bullet);
		run(world, 0.2);
		CHECK_EQ(fast.getPosition().x < 20, bullet);
		wall.destroy();
		fast.destroy();
	}
}

TEST(physics3d, terrain)
{
	World world = physics3d::newWorld();
	// The height is the X coordinate, on a grid of 9 points with a distance of 2.
	std::vector<float> heights;
	for (int z = 0; z < 9; z++)
	{
		for (int x = 0; x < 9; x++)
			heights.push_back((float) x);
	}
	physics3d::Body terrain = physics3d::newBody(world, newHeightFieldShape(heights, {2, 0.5f, 2}), BodyType::Static, {});
	for (Vec2 point : {Vec2{1, 1}, Vec2{8, 3.3f}, Vec2{15, 15}})
	{
		std::optional<RayCastHit> hit = world.rayCast({point.x, 50, point.y}, {point.x, -50, point.y});
		CHECK(hit && hit->body == terrain);
		if (hit)
		{
			CHECK_NEAR(hit->point.y, point.x / 4, 0.02);
			CHECK_VEC(hit->normal, math::normalize({-0.25f, 1, 0}), 0.02f);
		}
	}
	CHECK(!world.rayCast({17, 50, 1}, {17, -50, 1}));

	// Bodies rest on a mesh, which faces up.
	physics3d::newBody(world, newMeshShape({{-10, 0, -10}, {-10, 0, 10}, {10, 0, 10}, {10, 0, -10}}, {0, 1, 2, 0, 2, 3}), BodyType::Static, {100, 0, 0});
	physics3d::Body ball = newBall(world, {100, 2, 0});
	run(world, 2);
	CHECK_NEAR(ball.getPosition().y, 0.5, 0.05);
}

TEST(physics3d, contacts)
{
	World world = physics3d::newWorld();
	physics3d::Body floor = newFloor(world);
	physics3d::Body box = physics3d::newBody(world, newBoxShape({1, 1, 1}), BodyType::Dynamic, {0, 2, 0});
	std::vector<Contact> begins;
	int ends = 0;
	WorldCallbacks callbacks;
	callbacks.beginContact = [&](const Contact &contact) { begins.push_back(contact); };
	callbacks.endContact = [&](const physics3d::Body &, const physics3d::Body &) { ends++; };
	world.setCallbacks(callbacks);
	CHECK(!box.isTouching(floor));
	run(world, 1);
	CHECK_EQ(begins.size(), 1u);
	CHECK(begins.at(0).a == floor && begins.at(0).b == box);
	CHECK_VEC(begins.at(0).normal, (Vec3{0, 1, 0}), 0.01f);
	CHECK_NEAR(begins.at(0).position.y, 0, 0.15);
	CHECK_NEAR(begins.at(0).speed, std::sqrt(2 * 9.81 * 1.5), 0.3);
	CHECK(box.isTouching(floor) && floor.isTouching(box));

	// Bodies that fall asleep and wake up still touch.
	run(world, 3);
	CHECK(!box.isAwake());
	CHECK_EQ(world.getAwakeBodyCount(), 0);
	CHECK(box.isTouching(floor));
	box.setAwake(true);
	run(world, 0.2);
	CHECK(box.isTouching(floor));
	CHECK_EQ(begins.size(), 1u);
	CHECK_EQ(ends, 0);

	// Moving a body that is asleep ends the contact.
	run(world, 3);
	CHECK(!box.isAwake());
	box.setPosition({0, 5, 0});
	run(world, 0.1);
	CHECK_EQ(ends, 1);
	CHECK(!box.isTouching(floor));
	CHECK(floor.getTouchingBodies().empty());

	// Destroying a body wakes the ones on it, and reports the end.
	run(world, 5);
	CHECK(!box.isAwake());
	CHECK_EQ(box.getTouchingBodies().size(), 1u);
	bool reported = false;
	callbacks.endContact = [&](const physics3d::Body &a, const physics3d::Body &b) { reported = a == floor && b == box && a.isDestroyed(); };
	world.setCallbacks(callbacks);
	floor.destroy();
	CHECK(box.isAwake());
	CHECK(box.getTouchingBodies().empty());
	CHECK(!reported);
	run(world, 0.5);
	CHECK(reported);
	CHECK(box.getPosition().y < 0);
}

TEST(physics3d, contactChanges)
{
	// Counts contacts, which must begin before they end.
	World world = physics3d::newWorld();
	int contacts = 0, lowest = 0;
	std::function<void(const Contact &)> onBegin;
	WorldCallbacks callbacks;
	callbacks.beginContact = [&](const Contact &contact)
	{
		contacts++;
		if (onBegin)
			onBegin(contact);
	};
	callbacks.endContact = [&](const physics3d::Body &, const physics3d::Body &) { lowest = std::min(lowest, --contacts); };
	world.setCallbacks(callbacks);
	physics3d::Body floor = newFloor(world);
	Shape shape = newBoxShape({1, 1, 1});
	auto rest = [&]()
	{
		physics3d::Body box = physics3d::newBody(world, shape, BodyType::Dynamic, {0, 0.5f, 0});
		run(world, 2);
		CHECK(!box.isAwake() && box.isTouching(floor));
		return box;
	};

	// Bodies that are put away do not touch anything, whether they sleep or not.
	for (bool isAsleep : {false, true})
	{
		physics3d::Body box = rest();
		if (!isAsleep)
			box.setAwake(true);
		box.setPosition({0, 500, 0});
		box.setAwake(false);
		run(world, 0.1);
		CHECK(!box.isTouching(floor));
		CHECK_EQ(contacts, 0);
		box.destroy();
	}
	physics3d::Body box = rest();
	box.setType(BodyType::Static);
	box.setPosition({0, 500, 0});
	run(world, 0.1);
	CHECK(!box.isTouching(floor));
	box.destroy();

	// A body falls when the one below it moves.
	box = rest();
	floor.setPosition({0, -20, 0});
	run(world, 0.5);
	CHECK(!box.isTouching(floor) && box.getPosition().y < 0);
	floor.setPosition({0, -0.5f, 0});
	box.destroy();
	run(world, 0.1);
	CHECK_EQ(contacts, 0);

	// Contacts whose beginning was not reported do not end.
	std::vector<physics3d::Body> others;
	for (int i = 0; i < 3; i++)
		others.push_back(newBall(world, {i * 0.8f, 20, i * 0.8f}));
	box = physics3d::newBody(world, newBoxShape({4, 1, 4}), BodyType::Kinematic, {0, 20, 0});
	onBegin = [&](const Contact &) { onBegin = nullptr; box.destroy(); };
	run(world, 0.1);
	for (physics3d::Body ball : others)
		ball.destroy();
	run(world, 0.1);
	CHECK_EQ(contacts, 0);
	CHECK_EQ(lowest, 0);

	// The other events are reported after an exception.
	onBegin = [&](const Contact &) { onBegin = nullptr; throw std::runtime_error("callback"); };
	physics3d::Body first = newBall(world, {0, 50, 0}), second = newBall(world, {0.5f, 50, 0}), third = newBall(world, {0, 50, 0.5f});
	bool threw = false;
	try
	{
		world.update(DT);
	}
	catch (const std::runtime_error &)
	{
		threw = true;
	}
	CHECK(threw);
	CHECK_EQ(contacts, 1);
	first.setGravityScale(0);
	world.update(DT);
	CHECK_EQ(contacts, 3);
	for (physics3d::Body ball : {first, second, third})
		ball.destroy();
	run(world, 0.1);
	CHECK_EQ(contacts, 0);
	CHECK_EQ(lowest, 0);

	// Meshes do not detect each other.
	Shape mesh = newMeshShape({{-2, 0, -2}, {-2, 0, 2}, {2, 0, 2}}, {0, 1, 2});
	BodySettings settings;
	settings.type = BodyType::Static;
	settings.position = {0, 100, 0};
	settings.sensor = true;
	physics3d::newBody(world, mesh, settings);
	physics3d::newBody(world, mesh, BodyType::Kinematic, {0, 100, 0}, math::rotation({1, 0, 0}, 1));
	run(world, 0.1);
	CHECK_EQ(contacts, 0);
}

TEST(physics3d, sensors)
{
	World world = physics3d::newWorld();
	newFloor(world);
	BodySettings settings;
	settings.type = BodyType::Static;
	settings.sensor = true;
	settings.position = {0, 1, 0};
	physics3d::Body sensor = physics3d::newBody(world, newBoxShape({2, 2, 2}), settings);

	// Every type of body is detected and passes through.
	int inside = 0;
	WorldCallbacks callbacks;
	callbacks.beginContact = [&](const Contact &contact) { inside += contact.a == sensor || contact.b == sensor; };
	callbacks.endContact = [&](const physics3d::Body &a, const physics3d::Body &b) { inside -= a == sensor || b == sensor; };
	world.setCallbacks(callbacks);
	physics3d::Body ball = newBall(world, {-4, 1.5f, 0}, {8, 0, 0});
	ball.setGravityScale(0);
	run(world, 0.5);
	CHECK_EQ(inside, 1);
	run(world, 0.6);
	CHECK_EQ(inside, 0);
	CHECK_NEAR(ball.getPosition().x, 4.8, 0.1);

	physics3d::Body platform = physics3d::newBody(world, newBoxShape({1, 1, 1}), BodyType::Kinematic, {-3, 1.2f, 0});
	platform.setLinearVelocity({6, 0, 0});
	run(world, 0.5);
	CHECK_EQ(inside, 1);
	platform.destroy();
	run(world, 0.1);
	CHECK_EQ(inside, 0);

	CharacterSettings person;
	person.position = {-3, 0, 0};
	Character character = newCharacter(world, person);
	for (int i = 0; i < 60; i++)
	{
		character.move({3, 0, 0}, DT);
		world.update(DT);
	}
	CHECK_EQ(inside, 1);
	CHECK(sensor.isTouching(character.getBody()));
	character.destroy();
	run(world, 0.1);
	CHECK_EQ(inside, 0);

	// A body that sleeps inside stays inside.
	physics3d::Body box = physics3d::newBody(world, newBoxShape({0.5f, 0.5f, 0.5f}), BodyType::Dynamic, {0, 0.5f, 0});
	run(world, 4);
	CHECK(!box.isAwake());
	CHECK_EQ(inside, 1);
}

TEST(physics3d, filters)
{
	World world = newEmptySpace();
	// Returns whether two bodies with these filters collide.
	auto collide = [&](FilterData a, FilterData b)
	{
		physics3d::Body first = newBall(world, {0, 0, 0});
		physics3d::Body second = newBall(world, {1.5f, 0, 0}, {-5, 0, 0});
		first.setFilterData(a);
		second.setFilterData(b);
		run(world, 0.3);
		bool result = math::length(first.getLinearVelocity()) > 0.1f;
		first.destroy();
		second.destroy();
		return result;
	};
	CHECK(collide({}, {}));
	CHECK(!collide({1, 2, 0}, {1, 0xFFFF, 0}));
	CHECK(collide({1, 2, 0}, {2, 1, 0}));
	CHECK(!collide({1, 0xFFFF, -1}, {1, 0xFFFF, -1}));
	CHECK(collide({1, 0, 3}, {1, 0, 3}));
	CHECK(collide({1, 0xFFFF, -1}, {1, 0xFFFF, -2}));

	// The function runs in the thread of the caller, and cannot change the world.
	int calls = 0;
	world.setContactFilter([&](const physics3d::Body &a, const physics3d::Body &)
	{
		calls++;
		a.getPosition();
		return false;
	});
	CHECK(!collide({}, {}));
	CHECK(calls > 0);
	for (auto change : std::vector<std::function<void(physics3d::Body)>>{
		[](physics3d::Body body) { body.destroy(); },
		[](physics3d::Body body) { body.setPosition({}); },
		[](physics3d::Body body) { body.getWorld().destroy(); },
		[](physics3d::Body body) { body.getWorld().update(DT); },
		[](physics3d::Body body) { newBall(body.getWorld(), {}); },
		[](physics3d::Body body) { body.getWorld().rayCast({}, {1, 0, 0}); }})
	{
		world.setContactFilter([&](const physics3d::Body &a, const physics3d::Body &) { change(a); return true; });
		physics3d::Body first = newBall(world, {0, 0, 0});
		physics3d::Body second = newBall(world, {0.5f, 0, 0});
		CHECK_THROWS(world.update(DT));
		CHECK_EQ(world.getBodyCount(), 2);
		first.destroy();
		second.destroy();
	}
	world.setContactFilter(nullptr);
	CHECK(collide({}, {}));
}

TEST(physics3d, callbacks)
{
	// Callbacks can destroy bodies and their world, and replace themselves.
	World world = newEmptySpace();
	for (int i = 0; i < 10; i++)
	{
		newBall(world, {i * 3.0f, 0, 0});
		newBall(world, {i * 3.0f + 0.5f, 0, 0});
	}
	int calls = 0;
	std::string text(100, 'x');
	WorldCallbacks callbacks;
	callbacks.beginContact = [&world, &calls, text](const Contact &contact)
	{
		calls += (int) text.size();
		world.setCallbacks({});
		physics3d::Body(contact.a).destroy();
	};
	world.setCallbacks(callbacks);
	world.update(DT);
	CHECK_EQ(calls, 1000);
	CHECK_EQ(world.getBodyCount(), 10);
	// This reports the ends of the contacts.
	world.update(DT);

	physics3d::Body a = newBall(world, {0, 50, 0}), b = newBall(world, {0.5f, 50, 0}), c = newBall(world, {0, 60, 0}), d = newBall(world, {0.5f, 60, 0});
	callbacks.beginContact = [&](const Contact &) { calls++; world.destroy(); };
	callbacks.endContact = [&](const physics3d::Body &, const physics3d::Body &) { calls++; };
	world.setCallbacks(callbacks);
	calls = 0;
	world.update(DT);
	CHECK_EQ(calls, 1);
	CHECK(world.isDestroyed() && a.isDestroyed() && d.isDestroyed());
	CHECK_THROWS(world.update(DT));
	CHECK_THROWS(a.getPosition());

	// Exceptions are passed on, and the world can still be used.
	world = newEmptySpace();
	callbacks.beginContact = [&](const Contact &) { throw std::runtime_error("callback"); };
	world.setCallbacks(callbacks);
	newBall(world, {});
	newBall(world, {0.5f, 0, 0});
	bool threw = false;
	try
	{
		world.update(DT);
	}
	catch (const std::runtime_error &)
	{
		threw = true;
	}
	CHECK(threw);
	world.update(DT);
	callbacks.beginContact = [&](const Contact &contact) { contact.a.getWorld().update(DT); };
	world.setCallbacks(callbacks);
	newBall(world, {0, 10, 0});
	newBall(world, {0.5f, 10, 0});
	CHECK_THROWS(world.update(DT));

	// Destroying user data can destroy other objects.
	auto onDestroy = [](const std::function<void()> &function) { return std::shared_ptr<void>(nullptr, [=](void *) { function(); }); };
	world = newEmptySpace();
	physics3d::Body first = newBall(world, {}), second = newBall(world, {5, 0, 0});
	first.setUserData(onDestroy([second]() mutable { if (!second.isDestroyed()) second.destroy(); }));
	second.setUserData(onDestroy([first]() mutable { if (!first.isDestroyed()) first.destroy(); }));
	physics3d::Joint joint = newPointJoint(first, second, {2, 0, 0});
	joint.setUserData(onDestroy([first]() mutable { if (!first.isDestroyed()) first.destroy(); }));
	joint.destroy();
	CHECK(first.isDestroyed() && second.isDestroyed());
	first = newBall(world, {});
	first.setUserData(onDestroy([&]() { calls = world.isDestroyed() ? 100 : 0; }));
	world.destroy();
	CHECK_EQ(calls, 100);
}

TEST(physics3d, queries)
{
	World world = newEmptySpace();
	Shape box = newBoxShape({1, 1, 1});
	physics3d::Body near = physics3d::newBody(world, box, BodyType::Static, {5, 0, 0});
	BodySettings settings;
	settings.position = {10, 0, 0};
	settings.filter.categories = 2;
	physics3d::Body far = physics3d::newBody(world, newCompoundShape({{box, {0, 5, 0}, {}}, {box, {0, 0, 0}, {}}, {box, {0, -5, 0}, {}}}), settings);
	settings.position = {2, 0, 0};
	settings.sensor = true;
	physics3d::Body sensor = physics3d::newBody(world, box, settings);

	std::optional<RayCastHit> hit = world.rayCast({0, 0, 0}, {20, 0, 0});
	CHECK(hit && hit->body == near);
	CHECK_VEC(hit->point, (Vec3{4.5f, 0, 0}), 0.001f);
	CHECK_VEC(hit->normal, (Vec3{-1, 0, 0}), 0.001f);
	CHECK_NEAR(hit->fraction, 4.5 / 20, 0.0001);
	CHECK(!world.rayCast({0, 0, 0}, {4, 0, 0}));
	CHECK(!world.rayCast({0, 0, 0}, {0, 0, 0}));
	QueryFilter filter;
	filter.categories = 2;
	hit = world.rayCast({0, 0, 0}, {20, 0, 0}, filter);
	CHECK(hit && hit->body == far);
	CHECK_EQ(hit->part, 1);
	CHECK_EQ(world.rayCast({0, 5, 0}, {20, 5, 0})->part, 0);
	filter = {};
	filter.ignored = {near};
	CHECK(world.rayCast({0, 0, 0}, {20, 0, 0}, filter)->body == far);
	filter = {};
	filter.sensors = true;
	std::vector<RayCastHit> hits = world.rayCastAll({0, 0, 0}, {20, 0, 0}, filter);
	CHECK_EQ(hits.size(), 3u);
	CHECK(hits[0].body == sensor && hits[1].body == near && hits[2].body == far);
	hit = world.rayCast({5, 0, 0}, {20, 0, 0});
	CHECK(hit && hit->body == near && hit->fraction == 0);

	Shape ball = newSphereShape(1);
	hit = world.shapeCast(ball, {0, 0, 0}, {20, 0, 0});
	CHECK(hit && hit->body == near);
	CHECK_NEAR(hit->fraction * 20, 3.5, 0.01);
	CHECK_VEC(hit->normal, (Vec3{-1, 0, 0}), 0.01f);
	CHECK_VEC(hit->point, (Vec3{4.5f, 0, 0}), 0.01f);
	CHECK(!world.shapeCast(ball, {0, 2.6f, 0}, {8, 2.6f, 0}));
	hit = world.shapeCast(newSphereShape(0.1f), {5, 0, 0}, {5, 5, 0});
	CHECK(hit && hit->body == near && hit->fraction == 0);
	Shape inner = newCompoundShape({{box, {0, 5, 0}, {}}, {box, {0, 0, 0}, {}}});
	physics3d::newBody(world, newCompoundShape({{inner, {}, {}}}), BodyType::Static, {200, 0, 0});
	CHECK_EQ(world.rayCast({190, 0, 0}, {210, 0, 0})->part, 0);
	Shape mesh = newMeshShape({{0, 0, 0}, {0, 0, 1}, {1, 0, 0}}, {0, 1, 2});
	CHECK_THROWS(world.shapeCast(mesh, {}, {1, 0, 0}));

	CHECK_EQ(world.getBodiesInShape(newSphereShape(6), {}).size(), 1u);
	CHECK(world.getBodiesInShape(newBoxShape({0.1f, 0.1f, 20}), {5, 0, 0}, math::rotation({0, 1, 0}, PI / 2)).size() == 2);
	CHECK(world.getBodiesInShape(ball, {0, 20, 0}).empty());
	CHECK_EQ(world.getBodiesInArea({{0, -1, -1}, {20, 1, 1}}).size(), 2u);
	CHECK_EQ(world.getBodiesInArea({{0, -1, -1}, {20, 1, 1}}, filter).size(), 3u);
	CHECK_THROWS(world.getBodiesInArea({{1, 0, 0}, {0, 0, 0}}));

	// Rays hit both sides of a mesh.
	physics3d::newBody(world, mesh, BodyType::Static, {0, 100, 0});
	CHECK_VEC(world.rayCast({0.2f, 101, 0.2f}, {0.2f, 99, 0.2f})->normal, (Vec3{0, 1, 0}), 0.001f);
	CHECK_VEC(world.rayCast({0.2f, 99, 0.2f}, {0.2f, 101, 0.2f})->normal, (Vec3{0, -1, 0}), 0.001f);
}

TEST(physics3d, joints)
{
	World world = physics3d::newWorld();
	Shape box = newBoxShape({1, 1, 1});
	physics3d::Body base = physics3d::newBody(world, box, BodyType::Static, {0, 10, 0});

	// A pendulum keeps its distance, and the joint carries its weight.
	physics3d::Body ball = newBall(world, {3, 10, 0});
	physics3d::Joint joint = newPointJoint(base, ball, {0, 10, 0});
	CHECK_EQ(joint.getType(), physics3d::JointType::Point);
	CHECK(joint.getBodyA() == base && joint.getBodyB() == ball);
	CHECK(joint.as<PointJoint>() && !joint.as<HingeJoint>());
	ball.setLinearDamping(2);
	run(world, 15);
	CHECK_VEC(ball.getPosition(), (Vec3{0, 7, 0}), 0.1f);
	ball.setLinearDamping(0);
	ball.setAwake(true);
	run(world, 0.2);
	CHECK_NEAR(joint.getForce() / (ball.getMass() * 9.81), 1, 0.02);
	// The force stays the same while the bodies are asleep.
	run(world, 5);
	CHECK(!ball.isAwake());
	world.update(0.001);
	CHECK_NEAR(joint.getForce() / (ball.getMass() * 9.81), 1, 0.05);
	joint.setEnabled(false);
	run(world, 0.5);
	CHECK(ball.getPosition().y < 6.5f);
	joint.destroy();
	CHECK(joint.isDestroyed() && base.getJoints().empty());
	CHECK_THROWS(joint.getForce());

	// A hinge has limits and a motor. The first body can be the world.
	physics3d::Body door = physics3d::newBody(world, newBoxShape({2, 2, 0.1f}), BodyType::Dynamic, {21, 10, 0});
	HingeJoint hinge = newHingeJoint({}, door, {20, 10, 0}, {0, 1, 0});
	CHECK(!hinge.getBodyA() && !hinge.getLimits());
	hinge.setMotorSpeed(1, 10000);
	run(world, 0.5);
	CHECK_NEAR(hinge.getAngle(), 0.5, 0.05);
	CHECK(door.getPosition().z < 0);
	hinge.setLimits(Interval(-0.5f, 1));
	run(world, 2);
	CHECK_NEAR(hinge.getAngle(), 1, 0.05);
	hinge.setMotorTarget(-0.25f, 100000);
	run(world, 3);
	CHECK_NEAR(hinge.getAngle(), -0.25, 0.02);
	CHECK_THROWS(hinge.setMotorTarget(0, 1, {0, 1}));
	hinge.stopMotor();
	CHECK(!hinge.isMotorEnabled());
	CHECK_THROWS(hinge.setLimits(Interval(0.5f, 1)));
	CHECK_THROWS(hinge.setLimits(Interval(-4, 1)));

	// A slider only moves along its axis.
	physics3d::Body lift = physics3d::newBody(world, box, BodyType::Dynamic, {40, 0, 0});
	SliderJoint slider = newSliderJoint({}, lift, {0, 2, 0});
	slider.setLimits(Interval(-1, 3));
	run(world, 2);
	CHECK_NEAR(slider.getPosition(), -1, 0.05);
	slider.setMotorSpeed(1, 100000);
	lift.applyLinearImpulse({10000, 0, 0});
	run(world, 2);
	CHECK_NEAR(slider.getPosition(), 1, 0.1);
	CHECK_VEC(lift.getPosition(), (Vec3{40, 1, 0}), 0.1f);

	// A rope and a spring.
	physics3d::Body weight = newBall(world, {60, 0, 0});
	DistanceJoint rope = newDistanceJoint({}, weight, {60, 1, 0}, {60, 0, 0});
	CHECK_NEAR(rope.getDistance().max, 1, 0.001);
	rope.setDistance({0, 4});
	run(world, 3);
	CHECK_NEAR(weight.getPosition().y, -3, 0.05);
	rope.setDistance(4);
	rope.setSpring({1, 0.5f});
	CHECK_EQ(rope.getSpring().frequency, 1);
	run(world, 5);
	CHECK_NEAR(weight.getPosition().y, -3 - 9.81 / std::pow(2 * PI, 2), 0.05);
	CHECK_THROWS(rope.setDistance({2, 1}));

	// Fixed bodies move together, and connected bodies do not collide.
	physics3d::Body left = physics3d::newBody(world, box, BodyType::Dynamic, {80, 0, 0});
	physics3d::Body right = physics3d::newBody(world, box, BodyType::Dynamic, {80.8f, 0, 0});
	FixedJoint fixed = newFixedJoint(left, right);
	left.setAngularVelocity({0, 0, 5});
	run(world, 1);
	CHECK_VEC(left.getLocalPoint(right.getPosition()), (Vec3{0.8f, 0, 0}), 0.02f);
	CHECK(!left.isTouching(right));
	fixed.destroy();
	run(world, 0.2);
	CHECK(math::length(left.getPosition() - right.getPosition()) > 0.85f);

	// An arm hangs at the limit of its joint.
	physics3d::Body arm = physics3d::newBody(world, newBoxShape({2, 0.2f, 0.2f}), BodyType::Dynamic, {101, 0, 0});
	SwingTwistJoint shoulder = newSwingTwistJoint({}, arm, {100, 0, 0}, {1, 0, 0}, 0.5f, {-0.2f, 0.2f});
	arm.setAngularDamping(3);
	run(world, 5);
	CHECK_NEAR(std::atan2(-arm.getPosition().y, arm.getPosition().x - 100), 0.5, 0.05);
	CHECK_EQ(shoulder.getSwingLimit(), 0.5f);
	shoulder.setLimits(3.1416f, {-3.1416f, 3.1416f});
	CHECK_NEAR(shoulder.getSwingLimit(), PI, 0.0001);

	CHECK_THROWS(newPointJoint(left, left, {}));
	CHECK_THROWS(newPointJoint({}, base, {}));
	CHECK_THROWS(newPointJoint(left, {}, {}));
	CHECK_THROWS(newHingeJoint({}, left, {}, {0, 0, 0}));
	World other = physics3d::newWorld();
	CHECK_THROWS(newPointJoint(left, newBall(other, {}), {}));

	// Destroying a body destroys its joints.
	arm.destroy();
	CHECK(shoulder.isDestroyed());
}

TEST(physics3d, character)
{
	World world = physics3d::newWorld();
	physics3d::Body floor = newFloor(world);
	Shape box = newBoxShape({1, 1, 1});
	// There are stairs, a wall, a slope that is too steep, and a low ceiling.
	for (int i = 0; i < 5; i++)
		physics3d::newBody(world, box, BodyType::Static, {5.0f + i, i * 0.3f - 0.2f, 0});
	physics3d::newBody(world, newBoxShape({1, 10, 10}), BodyType::Static, {-5, 5, 0});
	physics3d::newBody(world, newBoxShape({10, 1, 10}), BodyType::Static, {0, 2, 20}, math::rotation({1, 0, 0}, -1.2f));
	physics3d::newBody(world, newBoxShape({4, 1, 4}), BodyType::Static, {0, 1.8f, -10});

	CharacterSettings settings;
	settings.position = {0, 1, 0};
	Character character = newCharacter(world, settings);
	CHECK(character.getBody().getCharacter() == character);
	CHECK_EQ(world.getCharacters().size(), 1u);
	auto walk = [&](Vec3 direction, double time)
	{
		for (int i = 0; i < std::lround(time / DT); i++)
		{
			Vec3 velocity = character.getVelocity();
			character.move({direction.x, velocity.y - 9.81f * (float) DT + direction.y, direction.z}, DT);
			direction.y = 0;
			world.update(DT);
		}
	};
	auto reset = [&](Vec3 position)
	{
		character.setPosition(position);
		walk({}, 0.5);
	};

	CHECK(!character.isOnGround());
	CHECK(!character.getGroundBody());
	walk({}, 1);
	CHECK(character.isOnGround());
	CHECK(character.getGroundBody() == floor);
	CHECK_VEC(character.getGroundNormal(), (Vec3{0, 1, 0}), 0.01f);
	CHECK_VEC(character.getPosition(), (Vec3{}), 0.05f);
	CHECK_VEC(character.getVelocity(), (Vec3{}), 0.01f);

	walk({2, 0, 0}, 1);
	CHECK_VEC(character.getPosition(), (Vec3{2, 0, 0}), 0.05f);
	CHECK_NEAR(character.getVelocity().x, 2, 0.01);
	walk({2, 0, 0}, 3.5);
	CHECK(character.getPosition().x > 8);
	CHECK_NEAR(character.getPosition().y, 1.5, 0.05);
	CHECK_NEAR(character.getVelocity().y, 0, 0.01);

	// It stays on the ground when it walks down the stairs.
	int inAir = 0;
	character.setPosition({9.2f, 1.5f, 0});
	walk({}, 0.2);
	for (int i = 0; i < 180; i++)
	{
		walk({-2, 0, 0}, DT);
		inAir += !character.isOnGround();
		CHECK(character.getVelocity().y > -2);
	}
	CHECK_NEAR(character.getPosition().y, 0, 0.05);
	CHECK(inAir < 5);

	reset({0, 0, 0});
	walk({-3, 0, 1}, 3);
	CHECK_NEAR(character.getPosition().x, -4.2, 0.05);
	CHECK_NEAR(character.getPosition().z, 3, 0.1);
	CHECK_NEAR(character.getVelocity().x, 0, 0.05);

	// Jumping reaches the height of an object with the same speed.
	reset({0, 0, 0});
	float highest = 0;
	walk({0, 5, 0}, DT);
	for (int i = 0; i < 90; i++)
	{
		walk({}, DT);
		highest = std::max(highest, character.getPosition().y);
	}
	CHECK_NEAR(highest, 25 / (2 * 9.81), 0.1);
	CHECK(character.isOnGround());

	// It falls like any object from an edge, at every rate.
	physics3d::newBody(world, newBoxShape({4, 1, 4}), BodyType::Static, {50, 9.5f, 0});
	for (float speed : {1.0f, 2.0f, 6.0f})
	{
		for (double rate : {30.0, 60.0, 144.0})
		{
			character.setPosition({51, 10, 0});
			while (character.getPosition().y > 5)
			{
				Vec3 velocity = character.getVelocity();
				character.move({speed, velocity.y - 9.81f / (float) rate, 0}, 1 / rate);
				float fallen = 10 - character.getPosition().y;
				CHECK(-character.getVelocity().y < std::sqrt(2 * 9.81f * std::max(fallen, 0.0f)) + 0.7f);
			}
		}
	}

	reset({0, 0, 10});
	walk({0, 0, 3}, 5);
	CHECK(character.getPosition().z < 19 && character.getPosition().y < 1);

	// It has to crouch below the ceiling, and cannot stand up there.
	reset({0, 0, 0});
	walk({0, 0, -3}, 4);
	CHECK(character.getPosition().z > -8);
	CHECK(character.setHeight(1));
	CHECK_EQ(character.getHeight(), 1);
	walk({0, 0, -3}, 1);
	CHECK(character.getPosition().z < -9);
	CHECK(!character.setHeight(1.8f));
	CHECK_EQ(character.getHeight(), 1);
	reset({0, 0, 0});
	CHECK(character.setHeight(1.8f));

	// Steps can be as high as the setting.
	for (float height : {0.38f, 0.45f})
	{
		physics3d::Body step = physics3d::newBody(world, newBoxShape({1, height, 4}), BodyType::Static, {2, height / 2, 0});
		reset({0, 0, 0});
		walk({2, 0, 0}, 1);
		CHECK_NEAR(character.getPosition().y, height < 0.4f ? height : 0, 0.05);
		step.destroy();
	}

	// It pushes objects, moves with platforms, and is found by queries.
	reset({0, 0, 0});
	physics3d::Body light = physics3d::newBody(world, newBoxShape({0.5f, 0.5f, 0.5f}, 50), BodyType::Dynamic, {1, 0.25f, 0});
	walk({2, 0, 0}, 1);
	CHECK(light.getPosition().x > 1.5f);
	light.destroy();
	physics3d::Body platform = physics3d::newBody(world, newBoxShape({3, 0.2f, 3}), BodyType::Kinematic, {0, 0.3f, -30});
	platform.setLinearVelocity({1, 0.5f, 0});
	character.setPosition({0, 0.4f, -30});
	for (int i = 0; i < 60; i++)
	{
		character.move(character.getGroundVelocity() + Vec3{0, -0.1f, 0}, DT);
		world.update(DT);
	}
	CHECK(character.getGroundBody() == platform);
	CHECK_NEAR(character.getPosition().x, platform.getPosition().x, 0.1);
	CHECK_NEAR(character.getPosition().y, platform.getPosition().y + 0.1, 0.05);
	Vec3 center = character.getPosition() + Vec3{0, 1, 0};
	std::optional<RayCastHit> hit = world.rayCast(center - Vec3{5, 0, 0}, center);
	CHECK(hit && hit->body.getCharacter() == character);

	CHECK_THROWS(character.getBody().setShape(box));
	CHECK_THROWS(character.getBody().setType(BodyType::Static));
	CHECK_THROWS(character.getBody().setPosition({}));
	CHECK_THROWS(character.getBody().setLinearVelocity({}));
	CHECK_THROWS(character.setHeight(0.5f));
	CHECK_THROWS(character.move({NAN, 0, 0}, DT));
	physics3d::Body body = character.getBody();
	body.destroy();
	CHECK(character.isDestroyed() && body.isDestroyed());
	CHECK(world.getCharacters().empty());
	CHECK_THROWS(character.getPosition());
	character = newCharacter(world, settings);
	world.destroy();
	CHECK(character.isDestroyed());
}

// Simulates a falling pile and returns the state of all bodies.
static std::vector<float> simulatePile(std::vector<int> &events)
{
	World world = physics3d::newWorld();
	newFloor(world);
	WorldCallbacks callbacks;
	std::vector<physics3d::Body> bodies;
	auto index = [&](const physics3d::Body &body) { return (int) (std::find(bodies.begin(), bodies.end(), body) - bodies.begin()); };
	callbacks.beginContact = [&](const Contact &contact) { events.push_back(index(contact.a) * 1000 + index(contact.b)); };
	world.setCallbacks(callbacks);
	math::RandomGenerator random = math::newRandomGenerator(5);
	std::vector<Shape> shapes = {newBoxShape({1, 1, 1}), newSphereShape(0.5f), newCapsuleShape(0.3f, 1.5f), newCylinderShape(0.5f, 1)};
	for (int i = 0; i < 200; i++)
		bodies.push_back(physics3d::newBody(world, shapes[i % 4], BodyType::Dynamic, {(float) random.random() * 4, 2 + i * 0.25f, (float) random.random() * 4}));
	run(world, 3);
	std::vector<float> result;
	for (const physics3d::Body &body : bodies)
	{
		Vec3 p = body.getPosition();
		Quat q = body.getRotation();
		result.insert(result.end(), {p.x, p.y, p.z, q.x, q.y, q.z, q.w});
	}
	return result;
}

TEST(physics3d, determinism)
{
	std::vector<int> firstEvents, secondEvents;
	std::vector<float> first = simulatePile(firstEvents);
	std::vector<float> second = simulatePile(secondEvents);
	CHECK(first == second);
	CHECK(firstEvents == secondEvents && firstEvents.size() > 200);
	// This is the same on every platform.
	uint32_t hash = 2166136261u;
	for (float value : first)
	{
		uint32_t bits;
		std::memcpy(&bits, &value, sizeof(bits));
		hash = (hash ^ bits) * 16777619u;
	}
	CHECK_EQ(hash, 1858110887u);
}

TEST(physics3d, limits)
{
	WorldSettings settings;
	settings.maxBodies = 10;
	settings.maxContacts = 4;
	World world = physics3d::newWorld(settings);
	newFloor(world);
	for (int i = 0; i < 9; i++)
		newBall(world, {i * 2.0f, 0.5f, 0});
	CHECK_THROWS(newBall(world, {}));
	CHECK_THROWS(newCharacter(world));
	CHECK_EQ(world.getBodyCount(), 10);
	CHECK_THROWS(run(world, 0.5));
	settings.maxBodies = 0;
	CHECK_THROWS(physics3d::newWorld(settings));

	// Several worlds can be updated in different threads.
	if (!thread::isSupported())
		return;
	std::vector<thread::Thread> threads;
	std::vector<World> worlds;
#ifdef __EMSCRIPTEN__
	const int COUNT = 2;
#else
	const int COUNT = 10;
#endif
	for (int i = 0; i < COUNT; i++)
	{
		World other = physics3d::newWorld();
		newFloor(other);
		newBall(other, {0, 3, 0});
		worlds.push_back(other);
		threads.push_back(thread::newThread([other]()
		{
			for (int j = 0; j < 18; j++)
				World(other).update(10 * DT, 10);
		}));
		threads.back().start();
	}
	for (int i = 0; i < COUNT; i++)
	{
		threads[i].wait();
		CHECK(threads[i].getError().empty());
		CHECK_NEAR(worlds[i].getBodies().at(1).getPosition().y, 0.5, 0.05);
	}
}
