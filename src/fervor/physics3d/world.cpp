#include "objects.h"

#include "thread/threads.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/CompoundShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

namespace fervor
{
namespace physics3d
{

love::Type WorldObject::type("World", &love::Object::type);

static constexpr int MAX_THREADS = 8;
static constexpr int MAX_AUTOMATIC_STEPS = 10;
// Jolt needs jobs for all steps at once, and only has a limited number.
static constexpr int MAX_STEPS = 50;
static constexpr double STEP_TIME = 1 / 60.0;
// Updates that need more memory than this allocate it.
static constexpr JPH::uint TEMPORARY_MEMORY = 4 * 1024 * 1024;

void checkFinite(float value, const char *name)
{
	if (!std::isfinite(value))
		throw love::Exception("The %s has to be a finite number.", name);
}

void checkFinite(Vec3 value, const char *name)
{
	for (float v : {value.x, value.y, value.z})
		checkFinite(v, name);
}

void checkPositive(float value, const char *name)
{
	checkFinite(value, name);
	if (value <= 0)
		throw love::Exception("The %s has to be positive.", name);
}

void checkNotNegative(float value, const char *name)
{
	checkFinite(value, name);
	if (value < 0)
		throw love::Exception("The %s must not be negative.", name);
}

JPH::Quat toJolt(const Quat &q)
{
	JPH::Quat result(q.x, q.y, q.z, q.w);
	float length = result.Length();
	if (!std::isfinite(length) || length < 1e-6f)
		throw love::Exception("The rotation is not valid.");
	return result / length;
}

JPH::SpringSettings toJolt(const Spring &spring)
{
	checkNotNegative(spring.frequency, "frequency");
	checkNotNegative(spring.damping, "damping");
	return JPH::SpringSettings(JPH::ESpringMode::FrequencyAndDamping, spring.frequency, spring.damping);
}

#ifdef JPH_ENABLE_ASSERTS
static bool onAssertFailed(const char *expression, const char *message, const char *file, JPH::uint line)
{
	// World::update throws in this case.
	if (std::strstr(expression, "EPhysicsUpdateError"))
		return false;
	std::fprintf(stderr, "%s:%u: %s %s\n", file, line, expression, message ? message : "");
	return true;
}
#endif

void initializeJolt()
{
	static std::once_flag once;
	std::call_once(once, []()
	{
		JPH::RegisterDefaultAllocator();
		JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = onAssertFailed;)
		// This is used until the program ends.
		JPH::Factory::sInstance = new JPH::Factory();
		JPH::RegisterTypes();
	});
}

// Object layers contain the filter data, whether the body can move, and whether its
// shape is a surface without an inside, like a mesh.
static constexpr int CATEGORIES_SHIFT = 0, COLLIDES_WITH_SHIFT = 16, GROUP_SHIFT = 32, MOVING_SHIFT = 48, SURFACE_SHIFT = 49;

JPH::ObjectLayer toLayer(const FilterData &filter, bool moving, const JPH::Shape *shape)
{
	return (JPH::ObjectLayer) filter.categories << CATEGORIES_SHIFT | (JPH::ObjectLayer) filter.collidesWith << COLLIDES_WITH_SHIFT
		| (JPH::ObjectLayer) (uint16_t) filter.group << GROUP_SHIFT | (JPH::ObjectLayer) moving << MOVING_SHIFT
		| (JPH::ObjectLayer) shape->MustBeStatic() << SURFACE_SHIFT;
}

FilterData toFilterData(JPH::ObjectLayer layer)
{
	return {(uint16_t) (layer >> CATEGORIES_SHIFT), (uint16_t) (layer >> COLLIDES_WITH_SHIFT), (int16_t) (layer >> GROUP_SHIFT)};
}

JPH::EMotionType toMotionType(BodyType type)
{
	switch (type)
	{
	case BodyType::Static:
		return JPH::EMotionType::Static;
	case BodyType::Kinematic:
		return JPH::EMotionType::Kinematic;
	default:
		return JPH::EMotionType::Dynamic;
	}
}

static bool isMoving(JPH::ObjectLayer layer)
{
	return (layer >> MOVING_SHIFT & 1) != 0;
}

static bool isSurface(JPH::ObjectLayer layer)
{
	return (layer >> SURFACE_SHIFT & 1) != 0;
}

class LayerFilter : public JPH::ObjectLayerPairFilter
{
public:
	bool ShouldCollide(JPH::ObjectLayer layerA, JPH::ObjectLayer layerB) const override
	{
		// Jolt cannot detect collisions between two surfaces.
		if ((!isMoving(layerA) && !isMoving(layerB)) || (isSurface(layerA) && isSurface(layerB)))
			return false;
		FilterData a = toFilterData(layerA), b = toFilterData(layerB);
		if (a.group != 0 && a.group == b.group)
			return a.group > 0;
		return (a.categories & b.collidesWith) != 0 && (b.categories & a.collidesWith) != 0;
	}
};

// Separates bodies that cannot move from the others, which speeds up updates.
class BroadPhaseLayers : public JPH::BroadPhaseLayerInterface, public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
	JPH::uint GetNumBroadPhaseLayers() const override { return 2; }
	JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override { return JPH::BroadPhaseLayer(isMoving(layer) ? 1 : 0); }
	bool ShouldCollide(JPH::ObjectLayer layer, JPH::BroadPhaseLayer other) const override
	{
		return isMoving(layer) || other == JPH::BroadPhaseLayer(1);
	}
};

static const LayerFilter layerFilter;
static const BroadPhaseLayers broadPhaseLayers;

// The threads that update worlds. They end when there are no more worlds.
class Threads
{
public:
	static std::shared_ptr<Threads> get()
	{
		static std::mutex mutex;
		static std::weak_ptr<Threads> current;
		std::lock_guard<std::mutex> lock(mutex);
		std::shared_ptr<Threads> threads = current.lock();
		if (!threads)
			current = threads = std::make_shared<Threads>();
		return threads;
	}

	Threads()
	{
#ifndef LOVE_EMSCRIPTEN
		// Browsers can only start threads while the main thread is not waiting.
		int count = std::min((int) std::thread::hardware_concurrency(), MAX_THREADS) - 1;
		if (count > 0)
		{
#ifdef LOVE_LINUX
			love::thread::ScopedDisableSignals disableSignals;
#endif
			jobs = std::make_unique<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, count);
			return;
		}
#endif
		jobs = std::make_unique<JPH::JobSystemSingleThreaded>(JPH::cMaxPhysicsJobs);
	}

	std::unique_ptr<JPH::JobSystem> jobs;
	// Held while a world uses the threads, because there are only enough jobs for one.
	std::mutex mutex;
};

WorldObject *getWorld(const World &handle)
{
	WorldObject *world = get<WorldObject>(handle);
	if (!world->system)
		throw love::Exception("Attempt to use a destroyed world.");
	return world;
}

WorldObject *changeWorld(const World &handle)
{
	WorldObject *world = getWorld(handle);
	world->checkUnlocked();
	return world;
}

WorldObject::WorldObject(const WorldSettings &settings)
{
	initializeJolt();
	checkFinite(settings.gravity, "gravity");
	if (settings.maxBodies < 1 || settings.maxBodies > (int) JPH::PhysicsSystem::cMaxBodiesLimit)
		throw love::Exception("The maximum number of bodies is not valid.");
	if (settings.maxContacts < 1 || settings.maxContacts > (int) std::min(JPH::PhysicsSystem::cMaxContactConstraintsLimit, JPH::PhysicsSystem::cMaxBodyPairsLimit / 4))
		throw love::Exception("The maximum number of contacts is not valid.");
	jointFilter = new JointFilter();
	threads = Threads::get();
	allocator = std::make_unique<JPH::TempAllocatorImplWithMallocFallback>(TEMPORARY_MEMORY);
	system = std::make_unique<JPH::PhysicsSystem>();
	// More pairs of bodies are close to each other than touch.
	system->Init(settings.maxBodies, 0, settings.maxContacts * 4, settings.maxContacts, broadPhaseLayers, broadPhaseLayers, layerFilter);
	system->SetGravity(toJolt(settings.gravity));
	system->SetContactListener(this);
}

WorldObject::~WorldObject()
{
	destroy();
}

void WorldObject::checkUnlocked() const
{
	if (isLocked)
		throw love::Exception("The contact filter can only read from the two bodies.");
}

void WorldObject::destroy()
{
	if (!system)
		return;
	// Destroying user data can call anything, so this happens at the end.
	std::vector<std::any> userData;
	auto oldBodies = std::move(bodies);
	auto oldJoints = std::move(joints);
	auto oldCharacters = std::move(characters);
	auto oldEvents = std::move(events);
	events.clear();
	WorldCallbacks oldCallbacks;
	std::swap(callbacks, oldCallbacks);
	std::function<bool(const Body &a, const Body &b)> oldFilter;
	std::swap(filter, oldFilter);

	for (auto &joint : oldJoints)
	{
		system->RemoveConstraint(joint->constraint);
		joint->constraint = nullptr;
		joint->world = nullptr;
		joint->a = joint->b = nullptr;
		userData.push_back(std::move(joint->userData));
	}
	for (auto &character : oldCharacters)
	{
		character->character = nullptr;
		character->world = nullptr;
	}
	for (auto &[id, body] : oldBodies)
	{
		if (!body->character)
		{
			getInterface().RemoveBody(id);
			getInterface().DestroyBody(id);
		}
		body->world = nullptr;
		body->body = nullptr;
		body->character = nullptr;
		body->joints.clear();
		body->touching.clear();
		userData.push_back(std::move(body->userData));
	}
	contacts.clear();
	sleepingContacts.clear();
	changes.clear();
	changedBodies.clear();
	system.reset();
	allocator.reset();
	singleThread.reset();
	threads.reset();
}

BodyObject *WorldObject::add(ShapeObject *shape, const BodySettings &settings)
{
	bool isDynamic = settings.type == BodyType::Dynamic;
	if (isDynamic && shape->shape->MustBeStatic())
		throw love::Exception("Dynamic bodies cannot have this shape.");
	checkFinite(settings.position, "position");
	checkFinite(settings.linearVelocity, "velocity");
	checkFinite(settings.angularVelocity, "velocity");
	checkNotNegative(settings.mass, "mass");
	checkNotNegative(settings.friction, "friction");
	checkNotNegative(settings.restitution, "restitution");
	checkNotNegative(settings.linearDamping, "damping");
	checkNotNegative(settings.angularDamping, "damping");
	checkFinite(settings.gravityScale, "gravity scale");
	checkLockedAxes(settings.lockedPosition, settings.lockedRotation);

	JPH::BodyCreationSettings s(shape->shape.GetPtr(), toJolt(settings.position), toJolt(settings.rotation), toMotionType(settings.type), toLayer(settings.filter, settings.type != BodyType::Static, shape->shape));
	// The mass is set below.
	s.mAllowDynamicOrKinematic = true;
	s.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
	s.mMassPropertiesOverride.mMass = 1;
	s.mMassPropertiesOverride.mInertia = JPH::Mat44::sIdentity();
	s.mFriction = settings.friction;
	s.mRestitution = settings.restitution;
	s.mLinearDamping = settings.linearDamping;
	s.mAngularDamping = settings.angularDamping;
	s.mGravityFactor = settings.gravityScale;
	s.mIsSensor = s.mCollideKinematicVsNonDynamic = settings.sensor;
	s.mMotionQuality = settings.bullet ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;
	s.mAllowSleeping = settings.sleepingAllowed;
	JPH::Body *b = getInterface().CreateBody(s);
	if (!b)
		throw love::Exception("The world has too many bodies.");

	love::StrongRef<BodyObject> body(new BodyObject(this, b, shape), love::Acquire::NORETAIN);
	body->mass = settings.mass;
	body->lockedPosition = settings.lockedPosition;
	body->lockedRotation = settings.lockedRotation;
	body->updateMass();
	bodies[body->id] = body;
	getInterface().AddBody(body->id, settings.type == BodyType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
	if (settings.type != BodyType::Static)
	{
		getInterface().SetLinearVelocity(body->id, toJolt(settings.linearVelocity));
		getInterface().SetAngularVelocity(body->id, toJolt(settings.angularVelocity));
	}
	return body;
}

BodyObject *WorldObject::addCharacterBody(JPH::BodyID id, ShapeObject *shape, CharacterObject *character)
{
	JPH::Body *b = system->GetBodyLockInterfaceNoLock().TryGetBody(id);
	love::StrongRef<BodyObject> body(new BodyObject(this, b, shape), love::Acquire::NORETAIN);
	body->character = character;
	bodies[id] = body;
	return body;
}

JointObject *WorldObject::add(JointType type, const JPH::TwoBodyConstraintSettings &settings, BodyObject *a, BodyObject *b, bool collideConnected)
{
	if (a == b || (a && a->world != b->world))
		throw love::Exception("A joint needs two different bodies of the same world.");
	if ((!a || !a->body->IsDynamic()) && !b->body->IsDynamic())
		throw love::Exception("At least one body of a joint has to be dynamic.");
	JPH::TwoBodyConstraint *constraint = settings.Create(a ? *a->body : JPH::Body::sFixedToWorld, *b->body);
	love::StrongRef<JointObject> joint(new JointObject(type, constraint, this, a, b, collideConnected), love::Acquire::NORETAIN);
	system->AddConstraint(constraint);
	joints.push_back(joint);
	b->joints.push_back(joint);
	if (a)
	{
		a->joints.push_back(joint);
		if (!collideConnected && jointFilter->pairs[getKey(a->id, b->id)]++ == 0)
		{
			for (BodyObject *body : {a, b})
				getInterface().SetCollisionGroup(body->id, JPH::CollisionGroup(jointFilter, body->id.GetIndexAndSequenceNumber(), 0));
		}
	}
	getInterface().ActivateConstraint(constraint);
	return joint;
}

CharacterObject *WorldObject::add(const CharacterSettings &settings)
{
	love::StrongRef<CharacterObject> character(new CharacterObject(this, settings), love::Acquire::NORETAIN);
	characters.push_back(character);
	return character;
}

template <typename T>
static void erase(std::vector<T> &values, const T &value)
{
	values.erase(std::remove(values.begin(), values.end(), value), values.end());
}

void WorldObject::remove(BodyObject *b)
{
	love::StrongRef<BodyObject> body(b);
	std::any userData = std::move(body->userData);
	std::vector<std::any> jointData;
	while (!body->joints.empty())
	{
		jointData.push_back(std::move(body->joints.back()->userData));
		remove(body->joints.back());
	}
	// Bodies that rested on this one have to fall.
	while (!body->touching.empty())
	{
		BodyObject *other = body->touching.back();
		getInterface().ActivateBody(other->id);
		endContact(getKey(body->id, other->id));
	}
	bodies.erase(body->id);
	if (!body->character)
	{
		getInterface().RemoveBody(body->id);
		getInterface().DestroyBody(body->id);
	}
	body->world = nullptr;
	body->body = nullptr;
	body->character = nullptr;
}

void WorldObject::remove(JointObject *j)
{
	love::StrongRef<JointObject> joint(j);
	std::any userData = std::move(joint->userData);
	getInterface().ActivateConstraint(joint->constraint);
	system->RemoveConstraint(joint->constraint);
	erase(joint->b->joints, j);
	if (joint->a)
	{
		erase(joint->a->joints, j);
		auto pair = jointFilter->pairs.find(getKey(joint->a->id, joint->b->id));
		if (!joint->collideConnected && --pair->second == 0)
			jointFilter->pairs.erase(pair);
	}
	erase(joints, joint);
	joint->constraint = nullptr;
	joint->world = nullptr;
	joint->a = joint->b = nullptr;
}

void WorldObject::remove(CharacterObject *c)
{
	love::StrongRef<CharacterObject> character(c);
	std::any userData = std::move(character->body->userData);
	remove(character->body.get());
	character->character = nullptr;
	character->world = nullptr;
	erase(characters, character);
}

BodyObject *WorldObject::find(JPH::BodyID id) const
{
	auto it = bodies.find(id);
	return it != bodies.end() ? it->second.get() : nullptr;
}

JPH::ValidateResult WorldObject::OnContactValidate(const JPH::Body &a, const JPH::Body &b, JPH::RVec3Arg, const JPH::CollideShapeResult &)
{
	if (!filter || filterError)
		return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
	// Exceptions cannot pass through Jolt.
	try
	{
		if (!filter(wrap<Body>(find(a.GetID())), wrap<Body>(find(b.GetID()))))
			return JPH::ValidateResult::RejectAllContactsForThisBodyPair;
	}
	catch (...)
	{
		filterError = std::current_exception();
	}
	return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
}

void WorldObject::OnContactAdded(const JPH::Body &a, const JPH::Body &b, const JPH::ContactManifold &manifold, JPH::ContactSettings &)
{
	JPH::RVec3 position = JPH::RVec3::sZero();
	JPH::uint count = manifold.mRelativeContactPointsOn1.size();
	for (JPH::uint i = 0; i < count; i++)
		position += manifold.GetWorldSpaceContactPointOn1(i) / (float) count;
	JPH::Vec3 velocity = a.GetPointVelocity(position) - b.GetPointVelocity(position);
	float speed = std::max(0.0f, velocity.Dot(manifold.mWorldSpaceNormal));

	std::lock_guard<std::mutex> lock(mutex);
	Changes &change = changes[getKey(a.GetID(), b.GetID())];
	Vec3 p = fromJolt(position), n = fromJolt(manifold.mWorldSpaceNormal);
	// Bodies can touch at several places, which are reported in any order.
	if (!change.added || std::tie(speed, p.x, p.y, p.z, n.x, n.y, n.z)
		> std::tie(change.speed, change.position.x, change.position.y, change.position.z, change.normal.x, change.normal.y, change.normal.z))
	{
		change.position = p;
		change.normal = n;
		change.speed = speed;
	}
	change.added = true;
}

void WorldObject::OnContactRemoved(const JPH::SubShapeIDPair &pair)
{
	std::lock_guard<std::mutex> lock(mutex);
	changes[getKey(pair.GetBody1ID(), pair.GetBody2ID())].removed = true;
}

bool WorldObject::isAwake(const BodyKey &key) const
{
	return find(key.first)->body->IsActive() || find(key.second)->body->IsActive();
}

bool WorldObject::isOverlapping(const BodyKey &key) const
{
	const JPH::Body &a = *find(key.first)->body, &b = *find(key.second)->body;
	if (!layerFilter.ShouldCollide(a.GetObjectLayer(), b.GetObjectLayer()) || !a.GetCollisionGroup().CanCollide(b.GetCollisionGroup()))
		return false;
	// Bodies can touch without overlapping.
	const JPH::PhysicsSettings &physics = system->GetPhysicsSettings();
	JPH::CollideShapeSettings settings;
	settings.mMaxSeparationDistance = physics.mSpeculativeContactDistance + physics.mPenetrationSlop;
	settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
	JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> collector;
	JPH::CollisionDispatch::sCollideShapeVsShape(a.GetShape(), b.GetShape(), JPH::Vec3::sOne(), JPH::Vec3::sOne(), a.GetCenterOfMassTransform(), b.GetCenterOfMassTransform(), {}, {}, settings, collector);
	return collector.HadHit();
}

void WorldObject::beginContact(const BodyKey &key, const Changes &change)
{
	BodyObject *a = find(key.first), *b = find(key.second);
	a->touching.push_back(b);
	b->touching.push_back(a);
	std::shared_ptr<bool> isReported = contacts[key] = std::make_shared<bool>(false);
	events.push_back({love::StrongRef<BodyObject>(a), love::StrongRef<BodyObject>(b), true, isReported, change});
}

void WorldObject::endContact(const BodyKey &key)
{
	BodyObject *a = find(key.first), *b = find(key.second);
	erase(a->touching, b);
	erase(b->touching, a);
	events.push_back({love::StrongRef<BodyObject>(a), love::StrongRef<BodyObject>(b), false, contacts[key], {}});
	contacts.erase(key);
	sleepingContacts.erase(key);
}

void WorldObject::updateContacts(const std::set<BodyKey> &awake)
{
	std::set<BodyKey> keys = awake;
	for (const auto &[key, change] : changes)
	{
		// Jolt also reports contacts of bodies that were destroyed.
		if (!find(key.first) || !find(key.second))
			continue;
		if (change.added && contacts.count(key) == 0)
			beginContact(key, change);
		keys.insert(key);
	}
	changes.clear();
	for (JPH::BodyID id : changedBodies)
	{
		if (BodyObject *body = find(id))
		{
			for (BodyObject *other : body->touching)
				keys.insert(getKey(id, other->id));
		}
	}
	changedBodies.clear();

	for (const BodyKey &key : keys)
	{
		if (contacts.count(key) == 0)
			continue;
		if (system->WereBodiesInContact(key.first, key.second))
			sleepingContacts.erase(key);
		else if (isAwake(key) || !isOverlapping(key))
			endContact(key);
		else
			sleepingContacts.insert(key);
	}
}

void WorldObject::callCallbacks()
{
	// Callbacks can replace the callbacks, add events and destroy the world.
	WorldCallbacks current = callbacks;
	for (size_t count = events.size(); count > 0 && system; count--)
	{
		ContactEvent event = std::move(events.front());
		events.pop_front();
		if (!event.isBegin)
		{
			if (*event.isReported && current.endContact)
				current.endContact(wrap<Body>(event.a), wrap<Body>(event.b));
			continue;
		}
		if (!event.a->world || !event.b->world)
			continue;
		*event.isReported = true;
		if (current.beginContact)
			current.beginContact({wrap<Body>(event.a), wrap<Body>(event.b), event.changes.position, event.changes.normal, event.changes.speed});
	}
}

void WorldObject::update(double dt, int steps)
{
	if (!std::isfinite(dt) || dt < 0)
		throw love::Exception("The time has to be a finite number that is not negative.");
	if (steps < 0 || steps > MAX_STEPS)
		throw love::Exception("The number of steps has to be between 0 and %d.", MAX_STEPS);
	if (isUpdating)
		throw love::Exception("A world cannot be updated by its own callbacks.");
	if (dt == 0)
		return;
	if (steps == 0)
		steps = (int) std::clamp(std::ceil(dt / STEP_TIME - 0.01), 1.0, (double) MAX_AUTOMATIC_STEPS);

	love::StrongRef<WorldObject> self(this);
	struct Flag
	{
		Flag(bool &value) : value(value) { value = true; }
		~Flag() { value = false; }
		bool &value;
	};
	Flag updating(isUpdating);

	if (!isOptimized)
		system->OptimizeBroadPhase();
	isOptimized = true;
	std::set<BodyKey> awake;
	for (const BodyKey &key : sleepingContacts)
	{
		if (isAwake(key))
			awake.insert(key);
	}

	auto isJointAwake = [](const JointObject *joint) { return joint->b->body->IsActive() || (joint->a && joint->a->body->IsActive()); };
	for (const auto &joint : joints)
		joint->isAwake = isJointAwake(joint);

	JPH::EPhysicsUpdateError error;
	if (filter)
	{
		if (!singleThread)
			singleThread = std::make_unique<JPH::JobSystemSingleThreaded>(JPH::cMaxPhysicsJobs);
		Flag locked(isLocked);
		error = system->Update((float) dt, steps, allocator.get(), singleThread.get());
	}
	else
	{
		std::lock_guard<std::mutex> lock(threads->mutex);
		error = system->Update((float) dt, steps, allocator.get(), threads->jobs.get());
	}
	for (const auto &joint : joints)
	{
		if (joint->isAwake || isJointAwake(joint))
			joint->stepTime = (float) dt / steps;
	}
	updateContacts(awake);
	if (filterError)
		std::rethrow_exception(std::exchange(filterError, nullptr));
	callCallbacks();
	if (error != JPH::EPhysicsUpdateError::None)
		throw love::Exception("The world has more contacts than its maximum.");
}

void World::update(double dt, int steps) { changeWorld(*this)->update(dt, steps); }

void World::destroy()
{
	love::StrongRef<WorldObject> world(changeWorld(*this));
	world->destroy();
}

bool World::isDestroyed() const { return !get<WorldObject>(*this)->system; }

void World::setCallbacks(const WorldCallbacks &callbacks)
{
	WorldCallbacks other = callbacks;
	std::swap(changeWorld(*this)->callbacks, other);
}

void World::setContactFilter(const std::function<bool(const Body &a, const Body &b)> &filter)
{
	std::function<bool(const Body &a, const Body &b)> other = filter;
	changeWorld(*this)->filter.swap(other);
}

void World::setGravity(Vec3 gravity)
{
	checkFinite(gravity, "gravity");
	changeWorld(*this)->system->SetGravity(toJolt(gravity));
}

Vec3 World::getGravity() const { return fromJolt(getWorld(*this)->system->GetGravity()); }
int World::getBodyCount() const { return (int) getWorld(*this)->bodies.size(); }
int World::getAwakeBodyCount() const { return (int) getWorld(*this)->system->GetNumActiveBodies(JPH::EBodyType::RigidBody); }

std::vector<Body> World::getBodies() const
{
	std::vector<Body> result;
	for (const auto &[id, body] : getWorld(*this)->bodies)
		result.push_back(wrap<Body>(body));
	return result;
}

std::vector<Joint> World::getJoints() const { return wrapAll<Joint>(getWorld(*this)->joints); }
std::vector<Character> World::getCharacters() const { return wrapAll<Character>(getWorld(*this)->characters); }

class QueryLayers : public JPH::ObjectLayerFilter
{
public:
	QueryLayers(const QueryFilter &filter) : categories(filter.categories) {}
	bool ShouldCollide(JPH::ObjectLayer layer) const override { return (toFilterData(layer).categories & categories) != 0; }

private:
	uint16_t categories;
};

class QueryBodies : public JPH::BodyFilter
{
public:
	QueryBodies(const QueryFilter &filter)
		: sensors(filter.sensors)
	{
		for (const Body &body : filter.ignored)
			ignored.push_back(get<BodyObject>(body)->id);
	}

	bool ShouldCollide(const JPH::BodyID &id) const override { return std::find(ignored.begin(), ignored.end(), id) == ignored.end(); }
	bool ShouldCollideLocked(const JPH::Body &body) const override { return sensors || !body.IsSensor(); }

private:
	bool sensors;
	std::vector<JPH::BodyID> ignored;
};

// Returns the index of the part of a compound shape.
static int getPart(const BodyObject *body, JPH::SubShapeID id)
{
	// Jolt does not create a compound shape for a single part.
	if (body->shape->shapeType != ShapeType::Compound || body->shape->partCount == 1)
		return 0;
	JPH::SubShapeID remainder;
	return (int) static_cast<const JPH::CompoundShape *>(body->shape->shape.GetPtr())->GetSubShapeIndexFromID(id, remainder);
}

// Creates a collector that only keeps the closest hit or all of them.
template <typename Hits, typename Cast, typename Convert>
static std::vector<RayCastHit> collect(Cast cast, Convert convert, bool all)
{
	std::vector<RayCastHit> result;
	if (all)
	{
		JPH::AllHitCollisionCollector<Hits> collector;
		cast(collector);
		collector.Sort();
		for (const auto &hit : collector.mHits)
			result.push_back(convert(hit));
	}
	else
	{
		JPH::ClosestHitCollisionCollector<Hits> collector;
		cast(collector);
		if (collector.HadHit())
			result.push_back(convert(collector.mHit));
	}
	return result;
}

static std::vector<RayCastHit> castRay(const World &handle, Vec3 from, Vec3 to, const QueryFilter &filter, bool all)
{
	checkFinite(from, "point");
	checkFinite(to, "point");
	WorldObject *world = changeWorld(handle);
	JPH::RRayCast ray(toJolt(from), toJolt(to - from));
	JPH::RayCastSettings settings;
	settings.mBackFaceModeTriangles = JPH::EBackFaceMode::CollideWithBackFaces;
	QueryLayers layers(filter);
	QueryBodies bodies(filter);
	return collect<JPH::CastRayCollector>([&](JPH::CastRayCollector &collector)
	{
		world->getQuery().CastRay(ray, settings, collector, {}, layers, bodies);
	}, [&](const JPH::RayCastResult &hit)
	{
		BodyObject *body = world->find(hit.mBodyID);
		JPH::RVec3 point = ray.GetPointOnRay(hit.mFraction);
		JPH::Vec3 normal = body->body->GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point);
		// Triangles have a front and back, and rays that start inside of a body do not
		// hit its surface.
		if (hit.mFraction == 0)
			normal = -ray.mDirection.NormalizedOr(JPH::Vec3::sAxisY());
		else if (normal.Dot(ray.mDirection) > 0)
			normal = -normal;
		return RayCastHit{wrap<Body>(body), fromJolt(point), fromJolt(normal), hit.mFraction, getPart(body, hit.mSubShapeID2)};
	}, all);
}

std::optional<RayCastHit> World::rayCast(Vec3 from, Vec3 to, const QueryFilter &filter) const
{
	std::vector<RayCastHit> hits = castRay(*this, from, to, filter, false);
	return hits.empty() ? std::nullopt : std::make_optional(hits[0]);
}

std::vector<RayCastHit> World::rayCastAll(Vec3 from, Vec3 to, const QueryFilter &filter) const
{
	return castRay(*this, from, to, filter, true);
}

std::optional<RayCastHit> World::shapeCast(const Shape &shape, Vec3 from, Vec3 to, const Quat &rotation, const QueryFilter &filter) const
{
	checkFinite(from, "point");
	checkFinite(to, "point");
	WorldObject *world = changeWorld(*this);
	const JPH::Shape *s = getShape(shape)->shape;
	if (s->MustBeStatic())
		throw love::Exception("This shape cannot be moved.");
	JPH::RShapeCast cast = JPH::RShapeCast::sFromWorldTransform(s, JPH::Vec3::sOne(), JPH::RMat44::sRotationTranslation(toJolt(rotation), toJolt(from)), toJolt(to - from));
	JPH::ShapeCastSettings settings;
	settings.mBackFaceModeTriangles = JPH::EBackFaceMode::CollideWithBackFaces;
	settings.mBackFaceModeConvex = JPH::EBackFaceMode::CollideWithBackFaces;
	settings.mReturnDeepestPoint = true;
	QueryLayers layers(filter);
	QueryBodies bodies(filter);
	std::vector<RayCastHit> hits = collect<JPH::CastShapeCollector>([&](JPH::CastShapeCollector &collector)
	{
		world->getQuery().CastShape(cast, settings, JPH::RVec3::sZero(), collector, {}, layers, bodies);
	}, [&](const JPH::ShapeCastResult &hit)
	{
		BodyObject *body = world->find(hit.mBodyID2);
		JPH::Vec3 normal = -hit.mPenetrationAxis.NormalizedOr(JPH::Vec3::sAxisY());
		return RayCastHit{wrap<Body>(body), fromJolt(hit.mContactPointOn2), fromJolt(normal), hit.mFraction, getPart(body, hit.mSubShapeID2)};
	}, false);
	return hits.empty() ? std::nullopt : std::make_optional(hits[0]);
}

// Returns bodies in the order of their IDs, without duplicates.
static std::vector<Body> toBodies(WorldObject *world, std::vector<JPH::BodyID> ids)
{
	std::sort(ids.begin(), ids.end());
	ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
	std::vector<Body> result;
	for (JPH::BodyID id : ids)
		result.push_back(wrap<Body>(world->find(id)));
	return result;
}

std::vector<Body> World::getBodiesInShape(const Shape &shape, Vec3 position, const Quat &rotation, const QueryFilter &filter) const
{
	checkFinite(position, "position");
	WorldObject *world = changeWorld(*this);
	const JPH::Shape *s = getShape(shape)->shape;
	if (s->MustBeStatic())
		throw love::Exception("This shape does not have an inside.");
	JPH::RMat44 transform = JPH::RMat44::sRotationTranslation(toJolt(rotation), toJolt(position)).PreTranslated(s->GetCenterOfMass());
	JPH::CollideShapeSettings settings;
	settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
	QueryLayers layers(filter);
	QueryBodies bodies(filter);
	JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collector;
	world->getQuery().CollideShape(s, JPH::Vec3::sOne(), transform, settings, toJolt(position), collector, {}, layers, bodies);
	std::vector<JPH::BodyID> ids;
	for (const JPH::CollideShapeResult &hit : collector.mHits)
		ids.push_back(hit.mBodyID2);
	return toBodies(world, ids);
}

std::vector<Body> World::getBodiesInArea(const BoundingBox &area, const QueryFilter &filter) const
{
	checkFinite(area.min, "area");
	checkFinite(area.max, "area");
	if (area.min.x > area.max.x || area.min.y > area.max.y || area.min.z > area.max.z)
		throw love::Exception("The minimum of an area must not be larger than the maximum.");
	WorldObject *world = changeWorld(*this);
	QueryLayers layers(filter);
	QueryBodies bodies(filter);
	JPH::AllHitCollisionCollector<JPH::CollideShapeBodyCollector> collector;
	world->system->GetBroadPhaseQuery().CollideAABox(JPH::AABox(toJolt(area.min), toJolt(area.max)), collector, {}, layers);
	std::vector<JPH::BodyID> ids;
	for (JPH::BodyID id : collector.mHits)
	{
		if (bodies.ShouldCollide(id) && bodies.ShouldCollideLocked(*world->find(id)->body))
			ids.push_back(id);
	}
	return toBodies(world, ids);
}

World newWorld(const WorldSettings &settings)
{
	return adopt<World>(new WorldObject(settings));
}

static const char *const BODY_TYPES[] = {"static", "dynamic", "kinematic"};
static const char *const SHAPE_TYPES[] = {"sphere", "box", "capsule", "cylinder", "convexhull", "compound", "mesh", "heightfield"};
static const char *const JOINT_TYPES[] = {"fixed", "point", "hinge", "slider", "distance", "swingtwist"};

const char *toString(BodyType value) { return getName(BODY_TYPES, value, 1); }
bool fromString(const std::string &name, BodyType &value) { return findName(BODY_TYPES, name, value, 1); }
const char *toString(ShapeType value) { return getName(SHAPE_TYPES, value, 1); }
bool fromString(const std::string &name, ShapeType &value) { return findName(SHAPE_TYPES, name, value, 1); }
const char *toString(JointType value) { return getName(JOINT_TYPES, value, 1); }
bool fromString(const std::string &name, JointType &value) { return findName(JOINT_TYPES, name, value, 1); }

}
}
