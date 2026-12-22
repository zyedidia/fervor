#include "test.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <stdexcept>

using physics::BodyType;

static const float PI = 3.14159265f;

// Runs a function when it is destroyed.
static std::shared_ptr<void> onDestroy(const std::function<void()> &function)
{
	return std::shared_ptr<void>(nullptr, [=](void *) { function(); });
}

TEST(physics, reentrancy)
{
	physics::World world = physics::newWorld();
	physics::newCircleBody(world, BodyType::Static, 0, 0, 10);
	physics::Body moving = physics::newCircleBody(world, BodyType::Dynamic, 5, 0, 10);

	// Callbacks can replace themselves and the world.
	int calls = 0;
	std::string text(100, 'x');
	physics::WorldCallbacks callbacks;
	callbacks.beginContact = [&world, &calls, text](const physics::Shape &, const physics::Shape &, physics::Contact &)
	{
		world.setCallbacks({});
		world.setContactFilter(nullptr);
		world = physics::newWorld();
		calls += (int) text.size();
	};
	world.setCallbacks(callbacks);
	world.update(0.1);
	CHECK_EQ(calls, 100);
	CHECK(moving.isDestroyed());
	CHECK_EQ(world.getBodyCount(), 0);

	// Destroying user data can destroy other objects.
	physics::Body first = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
	physics::Body second = physics::newCircleBody(world, BodyType::Dynamic, 100, 0, 10);
	second.setUserData(onDestroy([first]() mutable { if (!first.isDestroyed()) first.destroy(); }));
	physics::Shape a = physics::newCircleShape(second, 0, 0, 5);
	physics::Shape b = physics::newCircleShape(second, 0, 0, 5);
	b.setUserData(onDestroy([a]() mutable { if (!a.isDestroyed()) a.destroy(); }));
	second.destroy();
	CHECK(first.isDestroyed());
	CHECK(a.isDestroyed());

	first = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
	second = physics::newCircleBody(world, BodyType::Dynamic, 100, 0, 10);
	first.setUserData(onDestroy([second]() mutable { if (!second.isDestroyed()) second.destroy(); }));
	second.setUserData(onDestroy([first]() mutable { if (!first.isDestroyed()) first.destroy(); }));
	world.destroy();
	CHECK(first.isDestroyed() && second.isDestroyed());
}

TEST(physics, destroyInCallbacks)
{
	physics::World world;
	physics::Body ground, bullet;
	auto setUp = [&](const std::function<void()> &begin, const std::function<void()> &end)
	{
		world = physics::newWorld();
		ground = physics::newCircleBody(world, BodyType::Static, 0, 0, 10);
		bullet = physics::newCircleBody(world, BodyType::Dynamic, 5, 0, 10);
		physics::WorldCallbacks callbacks;
		if (begin)
			callbacks.beginContact = [=](const physics::Shape &, const physics::Shape &, physics::Contact &) { begin(); };
		if (end)
			callbacks.endContact = [=](const physics::Shape &, const physics::Shape &, physics::Contact &) { end(); };
		world.setCallbacks(callbacks);
	};
	auto destroyBullet = [&]() { if (!bullet.isDestroyed()) bullet.destroy(); };

	setUp(destroyBullet, destroyBullet);
	world.update(0.1);
	CHECK(bullet.isDestroyed());

	setUp(destroyBullet, [&]() { world.destroy(); });
	world.update(0.1);
	CHECK(world.isDestroyed());

	setUp({}, [&]() { world = physics::newWorld(); });
	world.update(0.1);
	bullet.destroy();
	CHECK(ground.isDestroyed());
	CHECK_EQ(world.getBodyCount(), 0);

	setUp({}, destroyBullet);
	world.update(0.1);
	ground.destroy();
	CHECK(bullet.isDestroyed());

	// Changing the type ends contacts as well.
	setUp({}, destroyBullet);
	world.update(0.1);
	bullet.setType(BodyType::Static);
	CHECK(bullet.isDestroyed());

	setUp({}, {});
	world.queryShapesInArea({{-50, -50}, {50, 50}}, [&](const physics::Shape &) { world.destroy(); return true; });
	CHECK(world.isDestroyed());

	setUp({}, {});
	world.rayCast({-50, 0}, {50, 0}, [&](const physics::RayCastHit &) { world = physics::newWorld(); return 1.0f; });
	CHECK(ground.isDestroyed());
}

TEST(physics, exceptionsInCallbacks)
{
	physics::World world = physics::newWorld();
	physics::Body ground = physics::newCircleBody(world, BodyType::Static, 0, 0, 10);
	physics::Body body = physics::newCircleBody(world, BodyType::Dynamic, 5, 0, 10);
	physics::WorldCallbacks callbacks;
	callbacks.beginContact = [](const physics::Shape &, const physics::Shape &, physics::Contact &) { throw std::runtime_error("begin"); };
	world.setCallbacks(callbacks);
	std::string error;
	try
	{
		world.update(0.1);
	}
	catch (const std::runtime_error &e)
	{
		error = e.what();
	}
	CHECK_EQ(error, "begin");
	CHECK(!world.isLocked());
	std::vector<physics::Contact> contacts = world.getContacts();
	CHECK_EQ(contacts.size(), 1u);
	world.release();
	CHECK(body.isDestroyed());
	CHECK(!contacts.at(0).isValid());

	physics::Body other = physics::newBody(physics::newWorld());
	world = physics::newWorld();
	body = physics::newBody(world);
	CHECK_THROWS(physics::newWeldJoint(body, other, {0, 0}));
}

TEST(physics, sensorChanges)
{
	physics::World world = physics::newWorld(0, 300);
	physics::Body door = physics::newRectangleBody(world, BodyType::Static, 0, 50, 100, 20);
	physics::Body ball = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
	door.getShape().setSensor(true);
	physics::WorldCallbacks callbacks;
	callbacks.beginContact = [&](const physics::Shape &, const physics::Shape &, physics::Contact &) { door.getShape().setSensor(false); };
	world.setCallbacks(callbacks);
	for (int i = 0; i < 60; i++)
		world.update(1 / 60.0);
	CHECK(ball.getY() < 40);

	// Sleeping bodies keep contacts that were made while a shape was a sensor.
	world = physics::newWorld();
	physics::Body zone = physics::newRectangleBody(world, BodyType::Static, 0, 0, 30, 30);
	zone.getShape().setSensor(true);
	physics::Body a = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
	physics::Body b = physics::newCircleBody(world, BodyType::Dynamic, 19.9f, 0, 10);
	for (int i = 0; i < 120; i++)
		world.update(1 / 60.0);
	zone.getShape().setSensor(false);
	world.update(1 / 60.0);
	b.applyLinearImpulse(-10, 0);
	for (int i = 0; i < 10; i++)
		world.update(1 / 60.0);
	CHECK(!world.isLocked());
}

TEST(physics, gearDependencies)
{
	for (int i = 0; i < 4; i++)
	{
		physics::World world = physics::newWorld();
		physics::Body ground = physics::newBody(world);
		physics::Body a = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
		physics::Body b = physics::newCircleBody(world, BodyType::Dynamic, 30, 0, 10);
		physics::RevoluteJoint jointA = physics::newRevoluteJoint(ground, a, {0, 0});
		physics::RevoluteJoint jointB = physics::newRevoluteJoint(ground, b, {30, 0});
		physics::GearJoint gear = physics::newGearJoint(jointA, jointB);
		world.update(0.01);
		CHECK(gear.getJointA() == jointA);
		switch (i)
		{
		case 0:
			jointA.destroy();
			CHECK(!jointB.isDestroyed());
			break;
		case 1:
			ground.destroy();
			break;
		case 2:
			b.destroy();
			CHECK(!jointA.isDestroyed());
			break;
		default:
			world.destroy();
		}
		CHECK(gear.isDestroyed());
		if (!world.isDestroyed())
			world.update(0.01);
	}

	// Gears are not simulated while a body of their joints is disabled.
	physics::World world = physics::newWorld();
	physics::Body disabled = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
	physics::Body a = physics::newCircleBody(world, BodyType::Dynamic, 30, 0, 10);
	physics::Body b = physics::newCircleBody(world, BodyType::Dynamic, 60, 0, 10);
	physics::GearJoint gear = physics::newGearJoint(physics::newRevoluteJoint(disabled, a, {0, 0}), physics::newRevoluteJoint(disabled, b, {5, 0}));
	CHECK_THROWS(physics::newGearJoint(gear.getJointA(), physics::newRevoluteJoint(disabled, a, {5, 0})));
	disabled.setEnabled(false);
	b.applyAngularImpulse(100);
	for (int i = 0; i < 10; i++)
		world.update(0.01);
	CHECK_NEAR(a.getAngle(), 0, 0.0001f);
	disabled.setEnabled(true);
	disabled.destroy();
	CHECK(gear.isDestroyed());
	CHECK(!a.isDestroyed());
}

TEST(physics, box2dErrors)
{
	// An error during a time step makes the world unusable.
	physics::World world = physics::newWorld(0, 300);
	physics::Body ball = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
	physics::newCircleShape(physics::newBody(world, 0, 30), std::nanf(""));
	CHECK_THROWS(world.update(1 / 60.0));
	CHECK(world.isDestroyed());
	CHECK(ball.isDestroyed());
	world.release();

	// A shape that cannot be created leaves nothing behind.
	world = physics::newWorld();
	physics::Body body = physics::newBody(world, 0, 0, BodyType::Dynamic);
	CHECK_THROWS(physics::newCircleShape(body, 1e30f));
	CHECK_EQ(body.getShapes().size(), 0u);
	world.update(1 / 60.0);
}

TEST(physics, errorsKeepContacts)
{
	physics::World world = physics::newWorld(0, 300);
	physics::newEdgeBody(world, BodyType::Static, {-100, 10}, {100, 10});
	physics::Body box = physics::newRectangleBody(world, BodyType::Dynamic, 0, 0, 20, 19);
	world.setContactFilter([](const physics::Shape &, const physics::Shape &) { return true; });
	for (int i = 0; i < 60; i++)
		world.update(1 / 60.0);
	physics::newCircleBody(world, BodyType::Dynamic, 500, 0, 10);
	physics::newCircleBody(world, BodyType::Dynamic, 505, 0, 10);
	physics::WorldCallbacks callbacks;
	callbacks.beginContact = [](const physics::Shape &, const physics::Shape &, physics::Contact &) { throw std::runtime_error("begin"); };
	world.setCallbacks(callbacks);
	box.getShape().setMask(2);
	box.setAwake(true);
	bool threw = false;
	try
	{
		world.update(1 / 60.0);
	}
	catch (const std::runtime_error &)
	{
		threw = true;
	}
	CHECK(threw);
	world.setCallbacks({});
	for (int i = 0; i < 60; i++)
		world.update(1 / 60.0);
	CHECK(box.getY() < 5);
}

TEST(physics, contactLifetime)
{
	// The bounding boxes of these circles overlap, but the circles do not.
	physics::World world = physics::newWorld();
	physics::Body a = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 10);
	physics::Body b = physics::newCircleBody(world, BodyType::Dynamic, 16, 16, 10);
	world.update(0.001);
	std::vector<physics::Contact> contacts = world.getContacts();
	CHECK_EQ(contacts.size(), 1u);
	CHECK(contacts[0].isValid() && !contacts[0].isTouching());
	b.destroy();
	CHECK(!contacts[0].isValid());

	b = physics::newCircleBody(world, BodyType::Dynamic, 16, 16, 10);
	world.update(0.001);
	contacts = world.getContacts();
	world.release();
	CHECK(!contacts.at(0).isValid());
}

TEST(physics, Body)
{
	physics::World world = physics::newWorld(1, 1);
	physics::Body body1 = physics::newBody(world, 0, 0);
	physics::Body body2 = physics::newBody(world, 30, 30, BodyType::Dynamic);
	physics::newRectangleShape(body1, 5, 5, 10, 10);
	physics::newRectangleShape(body2, 5, 5, 10, 10);
	CHECK_EQ(body1.getShapes().size(), 1u);
	CHECK(body1.getShape() == body1.getShapes()[0]);
	CHECK(body1.isEnabled());
	body2.setKinematicState({{40, 50}, 1, {3, 4}, 2});
	physics::KinematicState state = body2.getKinematicState();
	CHECK_NEAR(state.position.y, 50, 0.001f);
	CHECK_NEAR(state.angle, 1, 0.001f);
	CHECK_NEAR(state.linearVelocity.x, 3, 0.001f);
	CHECK_NEAR(state.angularVelocity, 2, 0.001f);
	body2.setKinematicState({{30, 30}, 0, {}, 0});
	body1.setBullet(true);
	CHECK(body1.isBullet());
	CHECK(body1.getWorld() == world);
	world.update(1);
	CHECK(!body1.isAwake());
	body1.setSleepingAllowed(false);
	body1.setType(BodyType::Dynamic);
	CHECK(body1.isAwake());
	CHECK(!body1.isTouching(body2));
	body2.setPosition(5, 5);
	world.update(1);
	CHECK(body1.isTouching(body2));
	CHECK_EQ(body1.getContacts().size(), 1u);
	CHECK(body1.getJoints().empty());
	physics::newDistanceJoint(body1, body2, {5, 5}, {10, 10}, true);
	CHECK_EQ(body1.getJoints().size(), 1u);
	CHECK_EQ(world.getBodyCount(), 2);

	body1.setAngle(0);
	body1.setPosition(10, 4);
	CHECK_NEAR(body1.getX(), 10, 0.001);
	CHECK_NEAR(body1.getWorldPoint({1, 1}).y, 5, 0.001);
	CHECK_NEAR(body1.getLocalPoints({{10, 4}, {11, 4}})[1].x, 1, 0.001);
	body1.setTransform({{1, 2}, PI});
	CHECK_NEAR(body1.getWorldVector({1, 0}).x, -1, 0.001);
	body1.setLinearVelocity(4, 5);
	CHECK_NEAR(body1.getLinearVelocity().x, 4, 0.001);
	body1.setFixedRotation(true);
	CHECK(body1.isFixedRotation());
	body1.setMass(10);
	CHECK_EQ(body1.getMass(), 10);
	CHECK(body1.hasCustomMassData());
	body1.setMassData({{3, 5}, 10, 1});
	CHECK_NEAR(body1.getMassData().center.y, 5, 0.001);
	CHECK_NEAR(body1.getMassData().inertia, 340, 0.5);
	body1.resetMassData();
	CHECK_NEAR(body1.getMassData().mass, 0.111, 0.001);

	CHECK(!body1.getUserData().has_value());
	body1.setUserData(std::string("cool"));
	CHECK_EQ(std::any_cast<std::string>(body1.getUserData()), "cool");
	CHECK(!body1.isDestroyed());
	body1.destroy();
	CHECK(body1.isDestroyed());
	CHECK_THROWS(body1.getX());
	CHECK_EQ(world.getBodyCount(), 1);
	CHECK_EQ(world.getJointCount(), 0);
	CHECK_THROWS(physics::Body().getX());
}

TEST(physics, Contact)
{
	physics::World world = physics::newWorld(1, 1);
	physics::Body body1 = physics::newBody(world, 0, 0, BodyType::Dynamic);
	physics::Body body2 = physics::newBody(world, 10, 10, BodyType::Dynamic);
	physics::Shape a = physics::newRectangleShape(body1, 10, 10);
	physics::Shape b = physics::newRectangleShape(body2, 10, 10);
	int begins = 0, preSolves = 0, impulses = 0;
	physics::Contact last;
	physics::WorldCallbacks callbacks;
	callbacks.beginContact = [&](const physics::Shape &shapeA, const physics::Shape &shapeB, physics::Contact &contact)
	{
		begins++;
		CHECK(shapeA == a);
		CHECK(shapeB == b);
		CHECK(contact.getShapes().first == a);
		CHECK_EQ(contact.getChildren().first, 0);
		CHECK_EQ(contact.getNormal(), (Vec2{1, 0}));
		CHECK_EQ(contact.getPositions().size(), 2u);
		CHECK_NEAR(contact.getPositions()[0].x, 5, 0.5);
		CHECK(contact.isTouching());
		CHECK_NEAR(contact.getFriction(), 0.2, 0.001);
		contact.setFriction(0.1f);
		CHECK_NEAR(contact.getFriction(), 0.1, 0.001);
		contact.resetFriction();
		CHECK_NEAR(contact.getFriction(), 0.2, 0.001);
		CHECK(world.isLocked());
		CHECK_THROWS(physics::newBody(world));
		last = contact;
	};
	callbacks.preSolve = [&](const physics::Shape &, const physics::Shape &, physics::Contact &) { preSolves++; };
	callbacks.postSolve = [&](const physics::Shape &, const physics::Shape &, physics::Contact &, const std::vector<physics::ContactImpulse> &i) { impulses += (int) i.size(); };
	world.setCallbacks(callbacks);
	world.update(1);
	CHECK_EQ(begins, 1);
	CHECK(preSolves > 0);
	CHECK(impulses > 0);
	CHECK(last.isValid());
	body2.destroy();
	CHECK(!last.isValid());
	CHECK_THROWS(last.getNormal());
}

TEST(physics, destroyInCallback)
{
	physics::World world = physics::newWorld();
	physics::Body ground = physics::newRectangleBody(world, BodyType::Static, 0, 0, 10, 10);
	physics::Body ball = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 5);
	physics::WorldCallbacks callbacks;
	callbacks.beginContact = [&](const physics::Shape &, const physics::Shape &, physics::Contact &) { ball.destroy(); };
	world.setCallbacks(callbacks);
	world.update(0.1);
	CHECK(ball.isDestroyed());
	CHECK_EQ(world.getBodyCount(), 1);
}

TEST(physics, Shape)
{
	physics::World world = physics::newWorld(0, 0, false);
	physics::Body body = physics::newBody(world, 0, 0, BodyType::Dynamic);
	physics::Shape shape = physics::newRectangleShape(body, 5, 5, 10, 10);
	CHECK_EQ(shape.getType(), physics::ShapeType::Polygon);
	CHECK_EQ(shape.getChildCount(), 1);
	CHECK(shape.getBody() == body);
	CHECK(shape.as<physics::PolygonShape>());
	CHECK(!shape.as<physics::CircleShape>());
	CHECK_EQ(shape.as<physics::PolygonShape>().getPoints().size(), 4u);
	CHECK_NEAR(shape.getMassData().mass, 0.111, 0.001);
	CHECK_NEAR(shape.computeMass(1000).inertia, 7407.4, 0.5);
	CHECK_NEAR(shape.getBoundingBox().max.x, 10.3, 0.1);
	CHECK_NEAR(shape.computeAABB({}).min.x, shape.getBoundingBox().min.x, 0.001);
	CHECK_THROWS(shape.getBoundingBox(1));
	CHECK(shape.testPoint({5, 5}));
	CHECK(!shape.testPoint({15, 15}));
	CHECK(shape.testPoint({{10, 10}, 0}, {15, 15}));
	std::optional<physics::RayCastOutput> hit = shape.rayCast({-10, 5}, {10, 5});
	CHECK(hit.has_value());
	CHECK_NEAR(hit->fraction, 0.5, 0.01);
	CHECK_EQ(hit->normal, (Vec2{-1, 0}));
	CHECK(!shape.rayCast({-10, 50}, {10, 50}));

	CHECK_EQ(shape.getCategory(), 1);
	CHECK_EQ(shape.getMask(), 0);
	shape.setCategory(0x34);
	shape.setMask(0x7);
	shape.setGroupIndex(-1);
	physics::FilterData filter = shape.getFilterData();
	CHECK_EQ(filter.categories, 0x34);
	CHECK_EQ(filter.collidesWith, 0xFFF8);
	CHECK_EQ(filter.group, -1);
	shape.setFilterData({2, 4, 3});
	CHECK_EQ(shape.getMask(), 0xFFFB);
	CHECK_EQ(shape.getGroupIndex(), 3);
	shape.destroy();
	CHECK(shape.isDestroyed());
	CHECK_THROWS(shape.getFriction());
	CHECK_THROWS(shape.destroy());
}

TEST(physics, shapeTypes)
{
	physics::World world = physics::newWorld();
	physics::Body body = physics::newBody(world);
	physics::CircleShape circle = physics::newCircleShape(body, 1, 2, 3);
	CHECK_NEAR(circle.getRadius(), 3, 0.001);
	CHECK_NEAR(circle.getPoint().y, 2, 0.001);
	circle.setRadius(5);
	CHECK_NEAR(circle.getRadius(), 5, 0.001);
	physics::EdgeShape edge = physics::newEdgeShape(body, {0, 0}, {10, 10});
	CHECK_NEAR(edge.getPoints()[1].x, 10, 0.001);
	physics::ChainShape chain = physics::newChainShape(body, true, {{0, 0}, {10, 0}, {10, 10}});
	CHECK_EQ(chain.getVertexCount(), 4);
	CHECK_EQ(chain.getChildCount(), 3);
	CHECK_NEAR(chain.getPoint(1).x, 10, 0.001);
	CHECK_NEAR(chain.getChildEdge(0).getPoints()[1].x, 10, 0.001);
	CHECK_THROWS(chain.getChildEdge(3));
	CHECK_THROWS(physics::newPolygonShape(body, {{0, 0}, {1, 1}}));
	CHECK_THROWS(physics::newChainShape(body, false, {}));
	CHECK_EQ(physics::newPolygonBody(world, BodyType::Dynamic, {{0, 0}, {30, 0}, {0, 30}}).getPosition(), (Vec2{10, 10}));
	CHECK(physics::newEdgeBody(world, BodyType::Static, {0, 0}, {10, 0}).getShape());
	CHECK(physics::newChainBody(world, BodyType::Static, false, {{0, 0}, {10, 0}}).getShape());
}

TEST(physics, collisionFilters)
{
	physics::World world = physics::newWorld(0, 0, false);
	physics::Body body1 = physics::newBody(world, 0, 0, BodyType::Dynamic);
	physics::Body body2 = physics::newBody(world, 5, 5, BodyType::Dynamic);
	physics::Shape a = physics::newRectangleShape(body1, 10, 10);
	physics::Shape b = physics::newRectangleShape(body2, 10, 10);
	int collisions = 0;
	physics::WorldCallbacks callbacks;
	callbacks.beginContact = [&](const physics::Shape &, const physics::Shape &, physics::Contact &) { collisions++; };
	world.setCallbacks(callbacks);
	auto collides = [&]()
	{
		collisions = 0;
		body2.setPosition(100, 100);
		world.update(1);
		body1.setPosition(0, 0);
		body2.setPosition(0, 0);
		world.update(1);
		return collisions > 0;
	};
	CHECK(collides());
	a.setGroupIndex(-1);
	b.setGroupIndex(-1);
	CHECK(!collides());
	a.setGroupIndex(0);
	b.setGroupIndex(0);
	a.setCategory(2);
	b.setMask(4);
	CHECK(collides());
	b.setMask(2);
	CHECK(!collides());
	b.setMask(0);
	world.setContactFilter([&](const physics::Shape &, const physics::Shape &) { return false; });
	CHECK(!collides());
	world.setContactFilter(nullptr);
	CHECK(collides());
}

TEST(physics, World)
{
	physics::World world = physics::newWorld(0, 0, false);
	physics::Body body = physics::newRectangleBody(world, BodyType::Dynamic, 0, 0, 10, 10);
	physics::Shape shape = body.getShape();
	CHECK_EQ(world.getBodies().size(), 1u);
	world.setGravity(1, 2);
	CHECK_NEAR(world.getGravity().y, 2, 0.001);
	CHECK_EQ(world.getShapesInArea({{0, 0}, {5, 5}}).size(), 1u);
	CHECK(world.getShapesInArea({{0, 0}, {5, 5}}, 2).empty());
	int found = 0;
	world.queryShapesInArea({{0, 0}, {5, 5}}, [&](const physics::Shape &s) { found += s == shape ? 1 : 0; return true; });
	CHECK_EQ(found, 1);
	std::optional<physics::RayCastHit> closest = world.rayCastClosest({-20, 0}, {20, 0});
	CHECK(closest.has_value());
	CHECK(closest->shape == shape);
	CHECK_NEAR(closest->point.x, -5, 0.01);
	CHECK_NEAR(closest->fraction, 0.375, 0.001);
	CHECK(world.rayCastAny({-20, 0}, {20, 0}).has_value());
	CHECK(!world.rayCastAny({-20, 0}, {20, 0}, 2));
	int hits = 0;
	world.rayCast({-20, 0}, {20, 0}, [&](const physics::RayCastHit &) { hits++; return 1.0f; });
	CHECK_EQ(hits, 1);
	world.translateOrigin(-10, -10);
	CHECK_NEAR(body.getX(), 10, 0.001);
	world.destroy();
	CHECK(world.isDestroyed());
	CHECK(body.isDestroyed());
	CHECK(shape.isDestroyed());
	CHECK_THROWS(world.update(1));
}

TEST(physics, joints)
{
	physics::World world = physics::newWorld(0, 0);
	physics::Body a = physics::newRectangleBody(world, BodyType::Dynamic, 0, 0, 10, 10);
	physics::Body b = physics::newRectangleBody(world, BodyType::Dynamic, 20, 0, 10, 10);

	physics::DistanceJoint distance = physics::newDistanceJoint(a, b, {0, 0}, {20, 0}, true);
	CHECK_NEAR(distance.getLength(), 20, 0.001);
	CHECK(distance.getBodyA() == a);
	CHECK_NEAR(distance.getAnchorB().x, 20, 0.001);
	CHECK(distance.getCollideConnected());
	physics::Joint generic = a.getJoints()[0];
	CHECK_EQ(generic.getType(), physics::JointType::Distance);
	CHECK(generic.as<physics::DistanceJoint>() == distance);
	CHECK(!generic.as<physics::MouseJoint>());
	generic.setUserData(5);
	CHECK_EQ(std::any_cast<int>(distance.getUserData()), 5);
	distance.destroy();
	CHECK(distance.isDestroyed());
	CHECK_THROWS(distance.getLength());

	physics::MouseJoint mouse = physics::newMouseJoint(a, 1, 2);
	mouse.setTarget(10, 11);
	CHECK_NEAR(mouse.getTarget().y, 11, 0.001);
	CHECK(mouse.getBodyA() == a);
	CHECK(!mouse.getBodyB());
	physics::RevoluteJoint revolute = physics::newRevoluteJoint(a, b, {10, 0});
	revolute.setLimits(-1, 1);
	revolute.setLimitsEnabled(true);
	CHECK_EQ(revolute.getUpperLimit(), 1);
	CHECK(revolute.areLimitsEnabled());
	physics::PrismaticJoint prismatic = physics::newPrismaticJoint(a, b, {10, 0}, {1, 0});
	CHECK_EQ(prismatic.getAxis(), (Vec2{1, 0}));
	physics::Body c = physics::newRectangleBody(world, BodyType::Dynamic, 40, 0, 10, 10);
	physics::GearJoint gear = physics::newGearJoint(revolute, physics::newPrismaticJoint(a, c, {20, 0}, {1, 0}), 2);
	CHECK_EQ(gear.getRatio(), 2);
	CHECK(gear.getJointA() == revolute);
	gear.destroy();
	physics::PulleyJoint pulley = physics::newPulleyJoint(a, b, {0, -50}, {20, -50}, {0, 0}, {20, 0}, 2);
	CHECK_EQ(pulley.getRatio(), 2);
	CHECK_NEAR(pulley.getGroundAnchorB().x, 20, 0.001);
	physics::FrictionJoint friction = physics::newFrictionJoint(a, b, {10, 0});
	friction.setMaxForce(3);
	CHECK_NEAR(friction.getMaxForce(), 3, 0.001);
	physics::WeldJoint weld = physics::newWeldJoint(a, b, {10, 0});
	weld.setDamping(2);
	CHECK_EQ(weld.getDamping(), 2);
	physics::WheelJoint wheel = physics::newWheelJoint(a, b, {10, 0}, {0, 1});
	CHECK_NEAR(wheel.getAxis().y, 1, 0.001);
	wheel.setMotorEnabled(true);
	CHECK(wheel.isMotorEnabled());
	physics::RopeJoint rope = physics::newRopeJoint(a, b, {0, 0}, {20, 0}, 50);
	CHECK_NEAR(rope.getMaxLength(), 50, 0.001);
	physics::MotorJoint motor = physics::newMotorJoint(a, b);
	motor.setLinearOffset(1, 2);
	CHECK_NEAR(motor.getLinearOffset().x, 1, 0.001);
	world.update(0.1);
}

TEST(physics, utilities)
{
	physics::World world = physics::newWorld();
	physics::Body a = physics::newCircleBody(world, BodyType::Dynamic, 0, 0, 5);
	physics::Body b = physics::newCircleBody(world, BodyType::Dynamic, 20, 0, 5);
	physics::Distance distance = physics::getDistance(a.getShape(), b.getShape());
	CHECK_NEAR(distance.distance, 10, 0.01);
	CHECK_NEAR(distance.pointA.x, 5, 0.01);
	physics::Spring spring = physics::computeLinearStiffness({5, 0.5f}, a, b);
	CHECK_NEAR(physics::computeLinearFrequency(spring, a, b).frequency, 5, 0.01);
	CHECK_NEAR(physics::computeAngularFrequency(physics::computeAngularStiffness({3, 0.5f}, a), a).frequency, 3, 0.01);
	CHECK_EQ(physics::getMeter(), 30);
	physics::setMeter(10);
	CHECK_EQ(physics::getMeter(), 10);
	physics::setMeter(30);
	CHECK_THROWS(physics::setMeter(0));
}
