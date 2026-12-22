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

#ifndef LOVE_PHYSICS_BOX2D_WORLD_H
#define LOVE_PHYSICS_BOX2D_WORLD_H

// LOVE
#include "common/Object.h"
#include "common/int.h"

// STD
#include <any>
#include <exception>
#include <functional>
#include <memory>
#include <vector>
#include <unordered_map>

// Box2D
#include <box2d/Box2D.h>

namespace love
{
namespace physics
{
namespace box2d
{

class Contact;
class Body;
class Shape;
class Joint;

/**
 * The World is the "God" container class,
 * which contains all Bodies and Joints. Shapes
 * are contained in their associated Body.
 *
 * Bodies in different worlds can obviously not
 * collide.
 *
 * The world also controls global parameters, like
 * gravity.
 **/
class World : public Object, public b2ContactListener, public b2ContactFilter, public b2DestructionListener
{
public:

	// Friends.
	friend class Joint;
	friend class DistanceJoint;
	friend class MouseJoint;
	friend class Body;
	friend class Shape;

	static love::Type type;

	struct RayCastHit
	{
		Shape *shape;
		b2Vec2 point;
		b2Vec2 normal;
		float fraction;
	};

	typedef std::function<void(Shape *a, Shape *b, Contact *contact)> ContactFunction;
	typedef std::function<void(Shape *a, Shape *b, Contact *contact, const b2ContactImpulse &impulse)> PostSolveFunction;
	typedef std::function<bool(Shape *a, Shape *b)> FilterFunction;
	typedef std::function<bool(Shape *shape)> QueryFunction;
	typedef std::function<float(const RayCastHit &hit)> RayCastFunction;

	struct Callbacks
	{
		ContactFunction begin;
		ContactFunction end;
		ContactFunction preSolve;
		PostSolveFunction postSolve;
	};

	class QueryCallback : public b2QueryCallback
	{
	public:
		QueryCallback(const QueryFunction &function);
		bool ReportFixture(b2Fixture *fixture) override;
	private:
		const QueryFunction &function;
	};

	class CollectCallback : public b2QueryCallback
	{
	public:
		CollectCallback(uint16 categoryMask);
		bool ReportFixture(b2Fixture *fixture) override;
		std::vector<Shape *> shapes;
	private:
		uint16 categoryMask;
	};

	class RayCastCallback : public b2RayCastCallback
	{
	public:
		RayCastCallback(const RayCastFunction &function);
		float ReportFixture(b2Fixture *fixture, const b2Vec2 &point, const b2Vec2 &normal, float fraction) override;
	private:
		const RayCastFunction &function;
	};

	class RayCastOneCallback : public b2RayCastCallback
	{
	public:
		RayCastOneCallback(uint16 categoryMask, bool any);
		virtual ~RayCastOneCallback() {};
		float ReportFixture(b2Fixture* fixture, const b2Vec2& point, const b2Vec2& normal, float fraction) override;

		b2Fixture *hitFixture;
		b2Vec2 hitPoint;
		b2Vec2 hitNormal;
		float hitFraction;

	private:
		uint16 categoryMask;
		bool any;
	};

	/**
	 * Creates a new world.
	 **/
	World();

	/**
	 * Creates a new world with the given gravity
	 * and whether or not the bodies should sleep when appropriate.
	 * @param gravity The gravity of the World.
	 * @param sleep True if the bodies should be able to sleep,
	 * false otherwise.
	 **/
	World(b2Vec2 gravity, bool sleep);

	virtual ~World();

	/**
	 * Updates everything in the world one timestep.
	 * This is called update() and not step() to conform
	 * with all other objects in LOVE.
	 * @param dt The timestep.
	 **/
	void update(float dt);
	void update(float dt, int velocityIterations, int positionIterations);

	// From b2ContactListener
	void BeginContact(b2Contact *contact);
	void EndContact(b2Contact *contact);
	void ContactDestroyed(b2Contact *contact);
	void PreSolve(b2Contact *contact, const b2Manifold *oldManifold);
	void PostSolve(b2Contact *contact, const b2ContactImpulse *impulse);

	// From b2ContactFilter
	bool ShouldCollide(b2Fixture *fixtureA, b2Fixture *fixtureB);

	// From b2DestructionListener
	void SayGoodbye(b2Fixture *fixture);
	void SayGoodbye(b2Joint *joint);

	/**
	 * Returns true if the Box2D world is alive.
	 **/
	bool isValid() const;

	/**
	 * Sets the functions called for the four collision events. Empty functions
	 * are ignored.
	 **/
	void setCallbacks(const Callbacks &callbacks);

	/**
	 * Sets the function which decides whether two Shapes should collide.
	 **/
	void setContactFilter(const FilterFunction &filter);

	/**
	 * Sets the current gravity of the World.
	 * @param x Gravity in the x-direction.
	 * @param y Gravity in the y-direction.
	 **/
	void setGravity(float x, float y);

	/**
	 * Gets the current gravity.
	 * @returns Gravity in the x-direction.
	 * @returns Gravity in the y-direction.
	 **/
	b2Vec2 getGravity() const;

	/**
	 * Translate the world origin.
	 * @param x The new world origin's x-coordinate relative to the old origin.
	 * @param y The new world origin's y-coordinate relative to the old origin.
	 **/
	void translateOrigin(float x, float y);

	/**
	 * Sets whether this World allows sleep.
	 * @param allow True to allow, false to disallow.
	 **/
	void setSleepingAllowed(bool allow);

	/**
	 * Returns whether this World allows sleep.
	 * @return True if allowed, false if disallowed.
	 **/
	bool isSleepingAllowed() const;

	/**
	 * Returns whether this World is currently locked.
	 * If it's locked, it's in the middle of a timestep.
	 * @return Whether the World is locked.
	 **/
	bool isLocked() const;

	/**
	 * Get the current body count.
	 * @return The number of bodies.
	 **/
	int getBodyCount() const;

	/**
	 * Get the current joint count.
	 * @return The number of joints.
	 **/
	int getJointCount() const;

	/**
	 * Get the current contact count.
	 * @return The number of contacts.
	 **/
	int getContactCount() const;

	/**
	 * Get an array of all the Bodies in the World.
	 * @return An array of Bodies.
	 **/
	std::vector<Body *> getBodies() const;

	/**
	 * Get an array of all the Joints in the World.
	 * @return An array of Joints.
	 **/
	std::vector<Joint *> getJoints() const;

	/**
	 * Get an array of all the Contacts in the World.
	 * @return An array of Contacts.
	 **/
	std::vector<StrongRef<Contact>> getContacts();
	StrongRef<Contact> getContact(b2Contact *contact);

	/**
	 * Gets the ground body.
	 * @return The ground body.
	 **/
	b2Body *getGroundBody() const;

	/**
	 * Calls a callback on all Shapes that overlap a given bounding box.
	 **/
	void queryShapesInArea(const b2AABB &box, const QueryFunction &function);

	/**
	 * Gets all Shapes that overlap a given bounding box.
	 **/
	std::vector<Shape *> getShapesInArea(const b2AABB &box, uint16 categoryMask);

	/**
	 * Raycasts the World for all Fixtures in the path of the ray.
	 **/
	void rayCast(b2Vec2 p1, b2Vec2 p2, const RayCastFunction &function);

	/**
	 * Raycasts the World for a single Shape, which is the closest one unless
	 * any is true.
	 **/
	bool rayCastOne(b2Vec2 p1, b2Vec2 p2, uint16 categoryMask, bool any, RayCastHit &hit);

	/**
	 * Destroy this world.
	 **/
	void destroy();

	/**
	 * Runs an operation of Box2D that can call user code. Objects that are
	 * destroyed by user code stay alive until the outermost operation is done.
	 * Exceptions from contact callbacks are also thrown at that point, so that
	 * they do not interrupt Box2D.
	 * @param lock Whether objects cannot be created during the operation.
	 **/
	void perform(const std::function<void()> &operation, bool lock = true);

	/**
	 * Destroys the gear joints that depend on a Box2D joint or body, which has to
	 * happen before it is destroyed.
	 **/
	void destroyGears(b2Joint *joint);
	void destroyGears(b2Body *body);

	/**
	 * Returns whether an operation is active.
	 **/
	bool isBusy() const { return activeOperations > 0; }

	/**
	 * Keeps the user data of a destroyed object until the active operation is
	 * done, because destroying it can run code that uses the World.
	 **/
	void discard(std::any &data);

	void registerObject(void *b2object, love::Object *object);
	void unregisterObject(void *b2object);
	love::Object *findObject(void *b2object) const;

private:

	void destroyNow();
	void abandon();
	void processDestructions();
	void processContact(ContactFunction Callbacks::*function, b2Contact *contact);

	// Pointer to the Box2D world.
	b2World *world;

	// Ground body
	b2Body *groundBody;

	// The list of to be destructed bodies.
	std::vector<Body *> destructBodies;
	std::vector<Shape *> destructShapes;
	std::vector<Joint *> destructJoints;
	bool destructWorld;

	int activeOperations = 0;
	int lockingOperations = 0;
	std::vector<std::any> discardedUserData;
	std::exception_ptr callbackError;

	// Contact callbacks. They are shared with the functions that call them, since
	// they can be replaced during a call.
	std::shared_ptr<const Callbacks> callbacks;
	std::shared_ptr<const FilterFunction> filter;

	std::unordered_map<void *, love::Object *> box2dObjectMap;

}; // World

} // box2d
} // physics
} // love

#endif // LOVE_PHYSICS_BOX2D_WORLD_H
