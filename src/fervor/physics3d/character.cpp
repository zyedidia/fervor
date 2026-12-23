#include "objects.h"

#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>

#include <algorithm>
#include <cfloat>

namespace fervor
{
namespace physics3d
{

love::Type CharacterObject::type("Character", &love::Object::type);

// The size of the body compared to the character. It is smaller so that the body
// does not push objects that the character touches.
static constexpr float BODY_SCALE = 0.9f;

static CharacterObject *getCharacter(const Character &handle)
{
	CharacterObject *character = get<CharacterObject>(handle);
	if (!character->world)
		throw love::Exception("Attempt to use a destroyed character.");
	return character;
}

static CharacterObject *changeCharacter(const Character &handle)
{
	CharacterObject *character = getCharacter(handle);
	character->world->checkUnlocked();
	return character;
}

// Creates a capsule that stands on the origin.
static JPH::Ref<JPH::Shape> newCapsule(float radius, float height, float scale)
{
	JPH::Ref<JPH::Shape> capsule = new JPH::CapsuleShape((height / 2 - radius) * scale, radius * scale);
	return new JPH::RotatedTranslatedShape(JPH::Vec3(0, height / 2, 0), JPH::Quat::sIdentity(), capsule);
}

static void checkSize(float radius, float height)
{
	checkPositive(radius, "radius");
	checkFinite(height, "height");
	if (height <= radius * 2)
		throw love::Exception("The height of a character has to be more than twice its radius.");
}

CharacterObject::CharacterObject(WorldObject *world, const CharacterSettings &settings)
	: world(world)
	, radius(settings.radius)
	, height(settings.height)
	, stepHeight(settings.stepHeight)
{
	checkFinite(settings.position, "position");
	checkSize(radius, height);
	checkPositive(settings.mass, "mass");
	checkNotNegative(settings.maxStrength, "strength");
	checkNotNegative(settings.maxSlope, "slope");
	checkNotNegative(settings.stepHeight, "step height");

	love::StrongRef<ShapeObject> shape(new ShapeObject(ShapeType::Capsule, newCapsule(radius, height, BODY_SCALE)), love::Acquire::NORETAIN);
	layer = toLayer(settings.filter, true, shape->shape);
	JPH::CharacterVirtualSettings s;
	s.SetEmbedded();
	s.mShape = newCapsule(radius, height, 1);
	s.mMass = settings.mass;
	s.mMaxStrength = settings.maxStrength;
	s.mMaxSlopeAngle = settings.maxSlope;
	// Only the lower end of the capsule can stand on something.
	s.mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), -radius);
	s.mEnhancedInternalEdgeRemoval = true;
	s.mInnerBodyShape = shape->shape;
	s.mInnerBodyLayer = layer;
	character = new JPH::CharacterVirtual(&s, toJolt(settings.position), JPH::Quat::sIdentity(), world->system.get());
	if (character->GetInnerBodyID().IsInvalid())
		throw love::Exception("The world has too many bodies.");
	minGroundNormal = character->GetCosMaxSlopeAngle();
	body.set(world->addCharacterBody(character->GetInnerBodyID(), shape, this));
}

void CharacterObject::move(Vec3 v, double dt)
{
	checkFinite(v, "velocity");
	checkFinite((float) dt, "time");
	if (dt < 0)
		throw love::Exception("The time must not be negative.");
	if (dt == 0)
		return;

	JPH::CharacterVirtual::ExtendedUpdateSettings settings;
	// The round end of the capsule can also slide over the edge of a step.
	float slide = radius * (1 - character->GetCosMaxSlopeAngle());
	settings.mWalkStairsStepUp = JPH::Vec3(0, std::max(stepHeight - slide, 0.0f), 0);
	settings.mStickToFloorStepDown = JPH::Vec3(0, -stepHeight, 0);
	Vec3 before = fromJolt(character->GetPosition());
	character->SetLinearVelocity(toJolt(v));
	character->ExtendedUpdate((float) dt, world->system->GetGravity(), settings, world->system->GetDefaultBroadPhaseLayerFilter(layer),
		world->system->GetDefaultLayerFilter(layer), {}, {}, *world->allocator);
	velocity = (fromJolt(character->GetPosition()) - before) / (float) dt;
	updateGround(isOnGround);
	// Steps and edges change the height at once, which is not a velocity.
	velocity.y = isOnGround ? getGroundVelocity().y : std::clamp(velocity.y, std::min(v.y, 0.0f), std::max(v.y, 0.0f));
}

void CharacterObject::updateGround(bool wasOnGround)
{
	JPH::CharacterBase::EGroundState state = character->GetGroundState();
	isOnGround = state == JPH::CharacterBase::EGroundState::OnGround;
	groundBody = character->GetGroundBodyID();
	groundNormal = fromJolt(character->GetGroundNormal());
	groundPoint = fromJolt(character->GetGroundPosition());
	if (!wasOnGround || state != JPH::CharacterBase::EGroundState::OnSteepGround)
		return;

	// While walking down stairs, the capsule touches the edge of a step. That is not
	// steep ground if the next step is below the center.
	JPH::RRayCast ray(character->GetPosition() + JPH::Vec3(0, radius, 0), JPH::Vec3(0, -radius - stepHeight, 0));
	JPH::RayCastResult hit;
	class Filter : public JPH::IgnoreSingleBodyFilter
	{
	public:
		using IgnoreSingleBodyFilter::IgnoreSingleBodyFilter;
		bool ShouldCollideLocked(const JPH::Body &other) const override { return !other.IsSensor(); }
	};
	if (!world->getQuery().CastRay(ray, hit, world->system->GetDefaultBroadPhaseLayerFilter(layer), world->system->GetDefaultLayerFilter(layer), Filter(body->id)))
		return;
	JPH::RVec3 point = ray.GetPointOnRay(hit.mFraction);
	JPH::Vec3 normal = world->find(hit.mBodyID)->body->GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point);
	if (normal.GetY() < minGroundNormal)
		return;
	isOnGround = true;
	groundBody = hit.mBodyID;
	groundNormal = fromJolt(normal);
	groundPoint = fromJolt(point);
}

Vec3 CharacterObject::getGroundVelocity() const
{
	BodyObject *ground = isOnGround ? world->find(groundBody) : nullptr;
	if (!ground)
		return {};
	// Jolt also follows the rotation of the ground.
	if (character->GetGroundState() != JPH::CharacterBase::EGroundState::OnGround)
		return fromJolt(ground->body->GetPointVelocity(toJolt(groundPoint)));
	character->UpdateGroundVelocity();
	return fromJolt(character->GetGroundVelocity());
}

void CharacterObject::setPosition(Vec3 position)
{
	checkFinite(position, "position");
	character->SetPosition(toJolt(position));
	character->RefreshContacts(world->system->GetDefaultBroadPhaseLayerFilter(layer), world->system->GetDefaultLayerFilter(layer), {}, {}, *world->allocator);
	updateGround(false);
}

bool CharacterObject::setHeight(float height)
{
	checkSize(radius, height);
	// Characters touch the ground, so small overlaps are accepted.
	float maxOverlap = height > this->height ? 1.5f * world->system->GetPhysicsSettings().mPenetrationSlop : FLT_MAX;
	if (!character->SetShape(newCapsule(radius, height, 1), maxOverlap, world->system->GetDefaultBroadPhaseLayerFilter(layer),
		world->system->GetDefaultLayerFilter(layer), {}, {}, *world->allocator))
		return false;
	this->height = height;
	body->shape.set(new ShapeObject(ShapeType::Capsule, newCapsule(radius, height, BODY_SCALE)), love::Acquire::NORETAIN);
	character->SetInnerBodyShape(body->shape->shape);
	updateGround(isOnGround);
	return true;
}

void Character::destroy()
{
	CharacterObject *character = changeCharacter(*this);
	character->world->remove(character);
}

bool Character::isDestroyed() const { return !get<CharacterObject>(*this)->world; }
World Character::getWorld() const { return wrap<World>(getCharacter(*this)->world); }
Body Character::getBody() const { return wrap<Body>(getCharacter(*this)->body); }
void Character::move(Vec3 velocity, double dt) { changeCharacter(*this)->move(velocity, dt); }
Vec3 Character::getVelocity() const { return getCharacter(*this)->velocity; }
void Character::setPosition(Vec3 position) { changeCharacter(*this)->setPosition(position); }
Vec3 Character::getPosition() const { return fromJolt(getCharacter(*this)->character->GetPosition()); }
bool Character::setHeight(float height) { return changeCharacter(*this)->setHeight(height); }
float Character::getHeight() const { return getCharacter(*this)->height; }

bool Character::isOnGround() const
{
	return getCharacter(*this)->isOnGround;
}

Vec3 Character::getGroundNormal() const { return isOnGround() ? getCharacter(*this)->groundNormal : Vec3(); }

Vec3 Character::getGroundVelocity() const { return getCharacter(*this)->getGroundVelocity(); }

Body Character::getGroundBody() const
{
	CharacterObject *character = getCharacter(*this);
	return isOnGround() ? wrap<Body>(character->world->find(character->groundBody)) : Body();
}

Character newCharacter(const World &world, const CharacterSettings &settings)
{
	return wrap<Character>(changeWorld(world)->add(settings));
}

}
}
