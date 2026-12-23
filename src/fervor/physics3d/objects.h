#pragma once

#include "fervor/internal.h"

#include "fervor/physics3d.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/GroupFilter.h>
#include <Jolt/Physics/Constraints/SpringSettings.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <deque>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <set>

namespace fervor
{
namespace physics3d
{

class BodyObject;
class CharacterObject;
class JointObject;
class Threads;
class WorldObject;

inline JPH::Vec3 toJolt(Vec3 v) { return JPH::Vec3(v.x, v.y, v.z); }
inline Vec3 fromJolt(JPH::Vec3Arg v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
inline Quat fromJolt(JPH::QuatArg q) { return {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}; }

// These throw if a value cannot be used.
void checkFinite(float value, const char *name);
void checkFinite(Vec3 value, const char *name);
void checkPositive(float value, const char *name);
void checkNotNegative(float value, const char *name);
JPH::Quat toJolt(const Quat &q);
JPH::SpringSettings toJolt(const Spring &spring);

// Prepares Jolt, which has to happen before using it.
void initializeJolt();

JPH::ObjectLayer toLayer(const FilterData &filter, bool moving, const JPH::Shape *shape);
FilterData toFilterData(JPH::ObjectLayer layer);
JPH::EMotionType toMotionType(BodyType type);
// Throws if every axis is locked.
void checkLockedAxes(Axes position, Axes rotation);

class ShapeObject : public love::Object
{
public:
	static love::Type type;

	ShapeObject(ShapeType shapeType, const JPH::Shape *shape, int partCount = 1)
		: shapeType(shapeType)
		, shape(shape)
		, partCount(partCount)
	{
	}

	const ShapeType shapeType;
	const JPH::RefConst<JPH::Shape> shape;
	const int partCount;
};

class BodyObject : public love::Object
{
public:
	static love::Type type;

	BodyObject(WorldObject *world, JPH::Body *body, ShapeObject *shape)
		: world(world)
		, body(body)
		, id(body->GetID())
		, shape(shape)
	{
	}

	JPH::MotionProperties *getMotion() const { return body->GetMotionPropertiesUnchecked(); }
	// Applies the mass and the locked axes.
	void updateMass();
	// Checks the contacts in the next update, and wakes the bodies that this one
	// touches. This has to be called when something moves or changes the body.
	void setChanged();

	// These are null after the body was destroyed.
	WorldObject *world;
	JPH::Body *body;
	CharacterObject *character = nullptr;

	const JPH::BodyID id;
	love::StrongRef<ShapeObject> shape;
	// The mass that was set, or 0 if it depends on the shape.
	float mass = 0;
	Axes lockedPosition;
	Axes lockedRotation;
	std::vector<JointObject *> joints;
	std::vector<BodyObject *> touching;
	std::any userData;
};

class JointObject : public love::Object
{
public:
	static love::Type type;

	JointObject(JointType jointType, JPH::TwoBodyConstraint *constraint, WorldObject *world, BodyObject *a, BodyObject *b, bool collideConnected)
		: jointType(jointType)
		, constraint(constraint)
		, world(world)
		, a(a)
		, b(b)
		, collideConnected(collideConnected)
	{
	}

	const JointType jointType;
	JPH::Ref<JPH::TwoBodyConstraint> constraint;
	// These are null after the joint was destroyed.
	WorldObject *world;
	BodyObject *a;
	BodyObject *b;
	const bool collideConnected;
	// Whether the last step included the joint, and the time of the last one that did.
	bool isAwake = false;
	float stepTime = 0;
	std::any userData;
};

class CharacterObject : public love::Object
{
public:
	static love::Type type;

	CharacterObject(WorldObject *world, const CharacterSettings &settings);

	void move(Vec3 velocity, double dt);
	void setPosition(Vec3 position);
	bool setHeight(float height);
	Vec3 getGroundVelocity() const;

	// These are null after the character was destroyed.
	WorldObject *world;
	JPH::Ref<JPH::CharacterVirtual> character;
	love::StrongRef<BodyObject> body;

	float radius;
	float height;
	float stepHeight;
	float minGroundNormal;
	JPH::ObjectLayer layer;
	Vec3 velocity;
	bool isOnGround = false;
	JPH::BodyID groundBody;
	Vec3 groundNormal;
	Vec3 groundPoint;

private:
	void updateGround(bool wasOnGround);
};

using BodyKey = std::pair<JPH::BodyID, JPH::BodyID>;

inline BodyKey getKey(JPH::BodyID a, JPH::BodyID b) { return a < b ? BodyKey(a, b) : BodyKey(b, a); }

// Keeps bodies that are connected by joints from colliding.
class JointFilter : public JPH::GroupFilter
{
public:
	bool CanCollide(const JPH::CollisionGroup &a, const JPH::CollisionGroup &b) const override
	{
		return pairs.find(getKey(JPH::BodyID(a.GetGroupID()), JPH::BodyID(b.GetGroupID()))) == pairs.end();
	}

	// The number of joints for each pair of bodies.
	std::map<BodyKey, int> pairs;
};

class WorldObject : public love::Object, private JPH::ContactListener
{
public:
	static love::Type type;

	WorldObject(const WorldSettings &settings);
	~WorldObject();

	void update(double dt, int steps);
	void destroy();
	// Throws while the contact filter is called.
	void checkUnlocked() const;

	BodyObject *add(ShapeObject *shape, const BodySettings &settings);
	JointObject *add(JointType type, const JPH::TwoBodyConstraintSettings &settings, BodyObject *a, BodyObject *b, bool collideConnected);
	CharacterObject *add(const CharacterSettings &settings);
	// Registers the body that Jolt created for a character.
	BodyObject *addCharacterBody(JPH::BodyID id, ShapeObject *shape, CharacterObject *character);
	void remove(BodyObject *body);
	void remove(JointObject *joint);
	void remove(CharacterObject *character);

	BodyObject *find(JPH::BodyID id) const;
	JPH::BodyInterface &getInterface() { return system->GetBodyInterfaceNoLock(); }
	const JPH::NarrowPhaseQuery &getQuery() const { return system->GetNarrowPhaseQueryNoLock(); }

	// This is null after the world was destroyed.
	std::unique_ptr<JPH::PhysicsSystem> system;
	std::unique_ptr<JPH::TempAllocator> allocator;
	std::map<JPH::BodyID, love::StrongRef<BodyObject>> bodies;
	std::vector<love::StrongRef<JointObject>> joints;
	std::vector<love::StrongRef<CharacterObject>> characters;
	WorldCallbacks callbacks;
	std::function<bool(const Body &a, const Body &b)> filter;
	std::set<JPH::BodyID> changedBodies;

private:
	// Collisions of a pair of bodies during an update.
	struct Changes
	{
		bool added = false;
		bool removed = false;
		Vec3 position;
		Vec3 normal;
		float speed = 0;
	};

	struct ContactEvent
	{
		love::StrongRef<BodyObject> a;
		love::StrongRef<BodyObject> b;
		bool isBegin;
		// Whether the start was reported. The end is only reported in that case.
		std::shared_ptr<bool> isReported;
		Changes changes;
	};

	// Jolt calls these in several threads.
	JPH::ValidateResult OnContactValidate(const JPH::Body &a, const JPH::Body &b, JPH::RVec3Arg base, const JPH::CollideShapeResult &result) override;
	void OnContactAdded(const JPH::Body &a, const JPH::Body &b, const JPH::ContactManifold &manifold, JPH::ContactSettings &settings) override;
	void OnContactRemoved(const JPH::SubShapeIDPair &pair) override;

	bool isAwake(const BodyKey &key) const;
	// Returns whether two bodies that are asleep still touch.
	bool isOverlapping(const BodyKey &key) const;
	void updateContacts(const std::set<BodyKey> &awake);
	void beginContact(const BodyKey &key, const Changes &changes);
	void endContact(const BodyKey &key);
	void callCallbacks();

	std::shared_ptr<Threads> threads;
	std::unique_ptr<JPH::JobSystem> singleThread;
	JPH::Ref<JointFilter> jointFilter;
	bool isOptimized = false;
	bool isLocked = false;
	bool isUpdating = false;
	std::exception_ptr filterError;

	std::mutex mutex;
	std::map<BodyKey, Changes> changes;
	// The bodies that touch, and whether that was reported.
	std::map<BodyKey, std::shared_ptr<bool>> contacts;
	// Contacts that Jolt does not report because both bodies are asleep.
	std::set<BodyKey> sleepingContacts;
	std::deque<ContactEvent> events;
};

// These return the object behind a handle and throw if it was destroyed. The ones
// for changes also throw while the contact filter is called.
ShapeObject *getShape(const Shape &handle);
WorldObject *getWorld(const World &handle);
WorldObject *changeWorld(const World &handle);
BodyObject *getBody(const Body &handle);
BodyObject *changeBody(const Body &handle);
JointObject *getJoint(const Joint &handle);
JointObject *changeJoint(const Joint &handle);

}
}
