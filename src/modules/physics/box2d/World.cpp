/**
 * Copyright (c) 2006-2026 LOVE Development Team
 *
 * This software is provided 'as-is', without any express or implied
 * warranty.  In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 **/

#include "World.h"

#include "Shape.h"
#include "Contact.h"
#include "Physics.h"
#include "Body.h"
#include "Joint.h"

namespace love
{
namespace physics
{
namespace box2d
{

love::Type World::type("World", &Object::type);

static Shape *getShape(b2Fixture *fixture)
{
	Shape *shape = (Shape *)(fixture->GetUserData().pointer);
	if (!shape)
		throw love::Exception("A Shape has escaped Memoizer!");
	return shape;
}

World::QueryCallback::QueryCallback(const QueryFunction &function)
	: function(function)
{
}

bool World::QueryCallback::ReportFixture(b2Fixture *fixture)
{
	return function(getShape(fixture));
}

World::CollectCallback::CollectCallback(uint16 categoryMask)
	: categoryMask(categoryMask)
{
}

bool World::CollectCallback::ReportFixture(b2Fixture *f)
{
	if (categoryMask != 0xFFFF && (categoryMask & f->GetFilterData().categoryBits) == 0)
		return true;

	shapes.push_back(getShape(f));
	return true;
}

World::RayCastCallback::RayCastCallback(const RayCastFunction &function)
	: function(function)
{
}

float World::RayCastCallback::ReportFixture(b2Fixture *fixture, const b2Vec2 &point, const b2Vec2 &normal, float fraction)
{
	return function({getShape(fixture), Physics::scaleUp(point), normal, fraction});
}

World::RayCastOneCallback::RayCastOneCallback(uint16 categoryMask, bool any)
	: hitFixture(nullptr)
	, hitPoint()
	, hitNormal()
	, hitFraction(1.0f)
	, categoryMask(categoryMask)
	, any(any)
{
}

float World::RayCastOneCallback::ReportFixture(b2Fixture *fixture, const b2Vec2 &point, const b2Vec2 &normal, float fraction)
{
	if (categoryMask != 0xFFFF && (categoryMask & fixture->GetFilterData().categoryBits) == 0)
		return -1;

	hitFixture = fixture;
	hitPoint = point;
	hitNormal = normal;
	hitFraction = fraction;

	// Returning the fraction makes sure it doesn't process anything farther away in subsequent iterations.
	return any ? 0 : fraction;
}

void World::SayGoodbye(b2Fixture *fixture)
{
	Shape *s = (Shape *)(fixture->GetUserData().pointer);
	// Hint implicit destruction with true.
	if (s) s->destroyNow(true);
}

void World::SayGoodbye(b2Joint *joint)
{
	Joint *j = (Joint *)(joint->GetUserData().pointer);
	// Hint implicit destruction with true.
	if (j) j->destroyNow(true);
}

void World::perform(const std::function<void()> &operation, bool lock)
{
	// User code can release the last reference to this World. The discarded user
	// data is destroyed before that reference.
	StrongRef<World> self(this);
	std::vector<std::any> discarded;
	std::exception_ptr error;

	activeOperations++;
	lockingOperations += lock ? 1 : 0;
	try
	{
		operation();
	}
	catch (...)
	{
		error = std::current_exception();
	}
	lockingOperations -= lock ? 1 : 0;

	if (activeOperations == 1)
	{
		lockingOperations++;
		try
		{
			processDestructions();
		}
		catch (...)
		{
			if (!error)
				error = std::current_exception();
		}
		lockingOperations--;

		std::exception_ptr fromCallback = std::exchange(callbackError, nullptr);
		if (!error)
			error = fromCallback;
		discarded.swap(discardedUserData);
	}
	activeOperations--;

	if (error)
		std::rethrow_exception(error);
}

void World::processDestructions()
{
	// An error in Box2D interrupted a time step.
	if (world != nullptr && world->IsLocked())
		abandon();

	// Destroying an object can call user code that destroys others.
	while (!destructBodies.empty() || !destructShapes.empty() || !destructJoints.empty())
	{
		for (Body *b : std::exchange(destructBodies, {}))
		{
			if (b->body != nullptr) b->destroyNow();
			// Release for reference in vector.
			b->release();
		}
		for (Shape *s : std::exchange(destructShapes, {}))
		{
			if (s->isValid()) s->destroyNow();
			// Release for reference in vector.
			s->release();
		}
		for (Joint *j : std::exchange(destructJoints, {}))
		{
			if (j->isValid()) j->destroyNow();
			// Release for reference in vector.
			j->release();
		}
	}

	if (destructWorld && world != nullptr)
		destroyNow();
}

void World::discard(std::any &data)
{
	if (data.has_value())
		discardedUserData.push_back(std::exchange(data, std::any()));
}

World::World()
	: world(nullptr)
	, destructWorld(false)
{
	world = new b2World(b2Vec2(0,0));
	world->SetAllowSleeping(true);
	world->SetContactListener(this);
	world->SetContactFilter(this);
	world->SetDestructionListener(this);
	b2BodyDef def;
	groundBody = world->CreateBody(&def);
	registerObject(world, this);
}

World::World(b2Vec2 gravity, bool sleep)
	: world(nullptr)
	, destructWorld(false)
{
	world = new b2World(Physics::scaleDown(gravity));
	world->SetAllowSleeping(sleep);
	world->SetContactListener(this);
	world->SetContactFilter(this);
	world->SetDestructionListener(this);
	b2BodyDef def;
	groundBody = world->CreateBody(&def);
	registerObject(world, this);
}

World::~World()
{
	if (world == nullptr)
		return;

	std::vector<std::any> discarded;
	activeOperations++;
	destroyNow();
	discarded.swap(discardedUserData);
}

void World::update(float dt)
{
	update(dt, 8, 3); // Box2D 2.3's recommended defaults.
}

void World::update(float dt, int velocityIterations, int positionIterations)
{
	if (isBusy())
		throw love::Exception("The world cannot be updated by one of its callbacks.");

	perform([&]() { world->Step(dt, velocityIterations, positionIterations); });
}

void World::BeginContact(b2Contact *contact)
{
	processContact(&Callbacks::begin, contact);
}

void World::EndContact(b2Contact *contact)
{
	processContact(&Callbacks::end, contact);

	// Letting the Contact know that the b2Contact will be destroyed any second.
	ContactDestroyed(contact);
}

void World::ContactDestroyed(b2Contact *contact)
{
	Contact *c = (Contact *)findObject(contact);
	if (c != nullptr)
		c->invalidate();
}

void World::PreSolve(b2Contact *contact, const b2Manifold *oldManifold)
{
	B2_NOT_USED(oldManifold); // not sure what to do with this
	processContact(&Callbacks::preSolve, contact);
}

void World::PostSolve(b2Contact *contact, const b2ContactImpulse *impulse)
{
	std::shared_ptr<const Callbacks> current = callbacks;
	if (!current || !current->postSolve || callbackError)
		return;

	try
	{
		StrongRef<Contact> c = getContact(contact);
		current->postSolve(getShape(contact->GetFixtureA()), getShape(contact->GetFixtureB()), c, *impulse);
	}
	catch (...)
	{
		callbackError = std::current_exception();
	}
}

bool World::ShouldCollide(b2Fixture *fixtureA, b2Fixture *fixtureB)
{
	const b2Filter &filterA = fixtureA->GetFilterData();
	const b2Filter &filterB = fixtureB->GetFilterData();

	// From b2_world_callbacks.cpp
	// 0 is the default group index. If they're customized to be the same group,
	// allow collisions if it's positive and disallow if it's negative.
	if (filterA.groupIndex != 0 && filterA.groupIndex == filterB.groupIndex)
		return filterA.groupIndex > 0;

	if ((filterA.maskBits & filterB.categoryBits) == 0 || (filterA.categoryBits & filterB.maskBits) == 0)
		return false;

	std::shared_ptr<const FilterFunction> current = filter;
	if (!current)
		return true;

	// The filter is also used after an error, because its result decides whether
	// existing contacts are kept.
	try
	{
		return (*current)(getShape(fixtureA), getShape(fixtureB));
	}
	catch (...)
	{
		if (!callbackError)
			callbackError = std::current_exception();
		return true;
	}
}

bool World::isValid() const
{
	return world != nullptr;
}

void World::setCallbacks(const Callbacks &callbacks)
{
	this->callbacks = std::make_shared<const Callbacks>(callbacks);
}

void World::setContactFilter(const FilterFunction &filter)
{
	this->filter = filter ? std::make_shared<const FilterFunction>(filter) : nullptr;
}

void World::processContact(ContactFunction Callbacks::*function, b2Contact *contact)
{
	std::shared_ptr<const Callbacks> current = callbacks;
	if (!current || !((*current).*function) || callbackError)
		return;

	try
	{
		StrongRef<Contact> c = getContact(contact);
		((*current).*function)(getShape(contact->GetFixtureA()), getShape(contact->GetFixtureB()), c);
	}
	catch (...)
	{
		callbackError = std::current_exception();
	}
}

StrongRef<Contact> World::getContact(b2Contact *contact)
{
	Contact *c = (Contact *)findObject(contact);
	if (c)
		return StrongRef<Contact>(c);
	return StrongRef<Contact>(new Contact(this, contact), Acquire::NORETAIN);
}

void World::setGravity(float x, float y)
{
	world->SetGravity(Physics::scaleDown(b2Vec2(x, y)));
}

b2Vec2 World::getGravity() const
{
	return Physics::scaleUp(world->GetGravity());
}

void World::translateOrigin(float x, float y)
{
	world->ShiftOrigin(Physics::scaleDown(b2Vec2(x, y)));
}

void World::setSleepingAllowed(bool allow)
{
	world->SetAllowSleeping(allow);
}

bool World::isSleepingAllowed() const
{
	return world->GetAllowSleeping();
}

bool World::isLocked() const
{
	return world->IsLocked() || lockingOperations > 0;
}

int World::getBodyCount() const
{
	return world->GetBodyCount()-1; // ignore the ground body
}

int World::getJointCount() const
{
	return world->GetJointCount();
}

int World::getContactCount() const
{
	return world->GetContactCount();
}

std::vector<Body *> World::getBodies() const
{
	std::vector<Body *> bodies;
	for (b2Body *b = world->GetBodyList(); b; b = b->GetNext())
	{
		if (b == groundBody)
			continue;
		Body *body = (Body *)(b->GetUserData().pointer);
		if (!body)
			throw love::Exception("A body has escaped Memoizer!");
		bodies.push_back(body);
	}
	return bodies;
}

std::vector<Joint *> World::getJoints() const
{
	std::vector<Joint *> joints;
	for (b2Joint *j = world->GetJointList(); j; j = j->GetNext())
	{
		Joint *joint = (Joint *)(j->GetUserData().pointer);
		if (!joint)
			throw love::Exception("A joint has escaped Memoizer!");
		joints.push_back(joint);
	}
	return joints;
}

std::vector<StrongRef<Contact>> World::getContacts()
{
	std::vector<StrongRef<Contact>> contacts;
	for (b2Contact *c = world->GetContactList(); c; c = c->GetNext())
		contacts.push_back(getContact(c));
	return contacts;
}

b2Body *World::getGroundBody() const
{
	return groundBody;
}

void World::queryShapesInArea(const b2AABB &box, const QueryFunction &function)
{
	QueryCallback query(function);
	perform([&]() { world->QueryAABB(&query, Physics::scaleDown(box)); }, false);
}

std::vector<Shape *> World::getShapesInArea(const b2AABB &box, uint16 categoryMask)
{
	CollectCallback query(categoryMask);
	world->QueryAABB(&query, Physics::scaleDown(box));
	return query.shapes;
}

void World::rayCast(b2Vec2 p1, b2Vec2 p2, const RayCastFunction &function)
{
	RayCastCallback raycast(function);
	perform([&]() { world->RayCast(&raycast, Physics::scaleDown(p1), Physics::scaleDown(p2)); }, false);
}

bool World::rayCastOne(b2Vec2 p1, b2Vec2 p2, uint16 categoryMask, bool any, RayCastHit &hit)
{
	RayCastOneCallback raycast(categoryMask, any);
	world->RayCast(&raycast, Physics::scaleDown(p1), Physics::scaleDown(p2));
	if (!raycast.hitFixture)
		return false;

	hit = {getShape(raycast.hitFixture), Physics::scaleUp(raycast.hitPoint), raycast.hitNormal, raycast.hitFraction};
	return true;
}

void World::destroy()
{
	if (world == nullptr)
		return;

	destructWorld = true;
	if (!isBusy())
		perform([]() {});
}

void World::destroyNow()
{
	// Destroying the callbacks can run other code, like destroying user data.
	discardedUserData.push_back(std::exchange(callbacks, nullptr));
	discardedUserData.push_back(std::exchange(filter, nullptr));

	// Cleaning up the world.
	b2Body *b = world->GetBodyList();
	while (b)
	{
		b2Body *t = b;
		b = b->GetNext();
		if (t == groundBody)
			continue;
		Body *body = (Body *)(t->GetUserData().pointer);
		if (!body)
			throw love::Exception("A body has escaped Memoizer!");
		body->destroyNow();
	}

	world->DestroyBody(groundBody);
	unregisterObject(world);

	delete world;
	world = nullptr;
}

void World::abandon()
{
	// The memory of the Box2D world cannot be freed in this state, but its objects
	// have to know that it is not usable.
	discardedUserData.push_back(std::exchange(callbacks, nullptr));
	discardedUserData.push_back(std::exchange(filter, nullptr));

	for (b2Contact *c = world->GetContactList(); c; c = c->GetNext())
		ContactDestroyed(c);
	for (b2Joint *j = world->GetJointList(); j; j = j->GetNext())
		SayGoodbye(j);
	for (b2Body *b = world->GetBodyList(); b; b = b->GetNext())
	{
		for (b2Fixture *f = b->GetFixtureList(); f; f = f->GetNext())
			SayGoodbye(f);
		Body *body = (Body *)(b->GetUserData().pointer);
		if (body)
			body->destroyNow(true);
	}

	unregisterObject(world);
	world = nullptr;
}

void World::destroyGears(b2Joint *joint)
{
	// Gear joints are attached to the second body of the joints they refer to.
	std::vector<Joint *> gears;
	for (b2JointEdge *je = joint->GetBodyB()->GetJointList(); je; je = je->next)
	{
		if (je->joint->GetType() != e_gearJoint)
			continue;
		b2GearJoint *gear = (b2GearJoint *) je->joint;
		if (gear->GetJoint1() == joint || gear->GetJoint2() == joint)
			gears.push_back((Joint *)(gear->GetUserData().pointer));
	}
	for (Joint *gear : gears)
		gear->destroyNow();
}

void World::destroyGears(b2Body *body)
{
	std::vector<b2Joint *> joints;
	for (b2JointEdge *je = body->GetJointList(); je; je = je->next)
	{
		if (je->joint->GetType() != e_gearJoint)
			joints.push_back(je->joint);
	}
	for (b2Joint *joint : joints)
		destroyGears(joint);
}

void World::registerObject(void *b2object, love::Object *object)
{
	box2dObjectMap[b2object] = object;
}

void World::unregisterObject(void *b2object)
{
	box2dObjectMap.erase(b2object);
}

love::Object *World::findObject(void *b2object) const
{
	auto it = box2dObjectMap.find(b2object);
	if (it != box2dObjectMap.end())
		return it->second;
	else
		return nullptr;
}

} // box2d
} // physics
} // love
