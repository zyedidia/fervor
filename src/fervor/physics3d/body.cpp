#include "objects.h"

#include <algorithm>

namespace fervor
{
namespace physics3d
{

love::Type BodyObject::type("Body", &love::Object::type);

BodyObject *getBody(const Body &handle)
{
	BodyObject *body = get<BodyObject>(handle);
	if (!body->world)
		throw love::Exception("Attempt to use a destroyed body.");
	return body;
}

BodyObject *changeBody(const Body &handle)
{
	BodyObject *body = getBody(handle);
	body->world->checkUnlocked();
	return body;
}

static JPH::BodyInterface &getInterface(const BodyObject *body)
{
	return body->world->getInterface();
}

void BodyObject::updateMass()
{
	JPH::MotionProperties *motion = getMotion();
	if (!motion)
		return;
	int allowed = 0, bit = 1;
	for (bool locked : {lockedPosition.x, lockedPosition.y, lockedPosition.z, lockedRotation.x, lockedRotation.y, lockedRotation.z})
	{
		allowed |= locked ? 0 : bit;
		bit *= 2;
	}
	JPH::MassProperties properties;
	if (shape->shape->MustBeStatic())
	{
		properties.mMass = 1;
		properties.mInertia = JPH::Mat44::sIdentity();
	}
	else
		properties = shape->shape->GetMassProperties();
	if (mass > 0)
		properties.ScaleToMass(mass);
	motion->SetMassProperties((JPH::EAllowedDOFs) allowed, properties);
}

void BodyObject::setChanged()
{
	world->changedBodies.insert(id);
	for (BodyObject *other : touching)
		world->getInterface().ActivateBody(other->id);
}

static void checkNotCharacter(const BodyObject *body)
{
	if (body->character)
		throw love::Exception("This cannot be changed for the body of a character.");
}

void Body::destroy()
{
	BodyObject *body = changeBody(*this);
	if (body->character)
		body->world->remove(body->character);
	else
		body->world->remove(body);
}

bool Body::isDestroyed() const { return !get<BodyObject>(*this)->world; }
World Body::getWorld() const { return wrap<World>(getBody(*this)->world); }
Character Body::getCharacter() const { return wrap<Character>(getBody(*this)->character); }

void Body::setPosition(Vec3 position)
{
	checkFinite(position, "position");
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	getInterface(body).SetPosition(body->id, toJolt(position), JPH::EActivation::Activate);
	body->setChanged();
}

Vec3 Body::getPosition() const { return fromJolt(getBody(*this)->body->GetPosition()); }

void Body::setRotation(const Quat &rotation)
{
	JPH::Quat q = toJolt(rotation);
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	getInterface(body).SetRotation(body->id, q, JPH::EActivation::Activate);
	body->setChanged();
}

Quat Body::getRotation() const { return fromJolt(getBody(*this)->body->GetRotation()); }
math::Transform Body::getTransform() const { return math::Transform(getPosition(), getRotation()); }
Vec3 Body::getCenterOfMass() const { return fromJolt(getBody(*this)->body->GetCenterOfMassPosition()); }

BoundingBox Body::getBoundingBox() const
{
	const JPH::AABox &box = getBody(*this)->body->GetWorldSpaceBounds();
	return {fromJolt(box.mMin), fromJolt(box.mMax)};
}

Vec3 Body::getWorldPoint(Vec3 local) const { return getPosition() + getRotation() * local; }
Vec3 Body::getLocalPoint(Vec3 world) const { return getRotation().inverse() * (world - getPosition()); }

void Body::moveTo(Vec3 position, const Quat &rotation, double dt)
{
	checkFinite(position, "position");
	checkPositive((float) dt, "time");
	JPH::Quat q = toJolt(rotation);
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	if (!body->body->IsKinematic())
		throw love::Exception("Only kinematic bodies can be moved to a position.");
	getInterface(body).MoveKinematic(body->id, toJolt(position), q, (float) dt);
}

void Body::setLinearVelocity(Vec3 velocity)
{
	checkFinite(velocity, "velocity");
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	getInterface(body).SetLinearVelocity(body->id, toJolt(velocity));
}

Vec3 Body::getLinearVelocity() const { return fromJolt(getBody(*this)->body->GetLinearVelocity()); }

void Body::setAngularVelocity(Vec3 velocity)
{
	checkFinite(velocity, "velocity");
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	getInterface(body).SetAngularVelocity(body->id, toJolt(velocity));
}

Vec3 Body::getAngularVelocity() const { return fromJolt(getBody(*this)->body->GetAngularVelocity()); }

Vec3 Body::getVelocityAt(Vec3 point) const { return fromJolt(getBody(*this)->body->GetPointVelocity(toJolt(point))); }

void Body::applyForce(Vec3 force)
{
	checkFinite(force, "force");
	BodyObject *body = changeBody(*this);
	getInterface(body).AddForce(body->id, toJolt(force));
}

void Body::applyForce(Vec3 force, Vec3 point)
{
	checkFinite(force, "force");
	checkFinite(point, "point");
	BodyObject *body = changeBody(*this);
	getInterface(body).AddForce(body->id, toJolt(force), toJolt(point));
}

void Body::applyTorque(Vec3 torque)
{
	checkFinite(torque, "torque");
	BodyObject *body = changeBody(*this);
	getInterface(body).AddTorque(body->id, toJolt(torque));
}

void Body::applyLinearImpulse(Vec3 impulse)
{
	checkFinite(impulse, "impulse");
	BodyObject *body = changeBody(*this);
	getInterface(body).AddImpulse(body->id, toJolt(impulse));
}

void Body::applyLinearImpulse(Vec3 impulse, Vec3 point)
{
	checkFinite(impulse, "impulse");
	checkFinite(point, "point");
	BodyObject *body = changeBody(*this);
	getInterface(body).AddImpulse(body->id, toJolt(impulse), toJolt(point));
}

void Body::applyAngularImpulse(Vec3 impulse)
{
	checkFinite(impulse, "impulse");
	BodyObject *body = changeBody(*this);
	getInterface(body).AddAngularImpulse(body->id, toJolt(impulse));
}

void Body::setShape(const Shape &shape)
{
	BodyObject *body = changeBody(*this);
	ShapeObject *s = physics3d::getShape(shape);
	checkNotCharacter(body);
	if (s->shape->MustBeStatic() && body->body->IsDynamic())
		throw love::Exception("Dynamic bodies cannot have this shape.");
	JPH::Vec3 offset = s->shape->GetCenterOfMass() - body->shape->shape->GetCenterOfMass();
	getInterface(body).SetShape(body->id, s->shape, false, JPH::EActivation::Activate);
	for (JointObject *joint : body->joints)
		joint->constraint->NotifyShapeChanged(body->id, offset);
	getInterface(body).SetObjectLayer(body->id, toLayer(getFilterData(), !body->body->IsStatic(), s->shape));
	body->shape.set(s);
	body->updateMass();
	body->setChanged();
}

Shape Body::getShape() const { return wrap<Shape>(getBody(*this)->shape); }

void Body::setType(BodyType type)
{
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	if (type == getType())
		return;
	if (type == BodyType::Dynamic && body->shape->shape->MustBeStatic())
		throw love::Exception("Dynamic bodies cannot have this shape.");
	getInterface(body).SetObjectLayer(body->id, toLayer(getFilterData(), type != BodyType::Static, body->shape->shape));
	getInterface(body).SetMotionType(body->id, toMotionType(type), JPH::EActivation::Activate);
	body->setChanged();
}

BodyType Body::getType() const
{
	switch (getBody(*this)->body->GetMotionType())
	{
	case JPH::EMotionType::Static:
		return BodyType::Static;
	case JPH::EMotionType::Kinematic:
		return BodyType::Kinematic;
	default:
		return BodyType::Dynamic;
	}
}

void Body::setMass(float mass)
{
	checkPositive(mass, "mass");
	BodyObject *body = changeBody(*this);
	body->mass = mass;
	body->updateMass();
}

float Body::getMass() const
{
	BodyObject *body = getBody(*this);
	return body->mass > 0 ? body->mass : wrap<Shape>(body->shape).getMass();
}

void Body::setFriction(float friction)
{
	checkNotNegative(friction, "friction");
	changeBody(*this)->body->SetFriction(friction);
}

float Body::getFriction() const { return getBody(*this)->body->GetFriction(); }

void Body::setRestitution(float restitution)
{
	checkNotNegative(restitution, "restitution");
	changeBody(*this)->body->SetRestitution(restitution);
}

float Body::getRestitution() const { return getBody(*this)->body->GetRestitution(); }

void Body::setLinearDamping(float damping)
{
	checkNotNegative(damping, "damping");
	changeBody(*this)->getMotion()->SetLinearDamping(damping);
}

float Body::getLinearDamping() const { return getBody(*this)->getMotion()->GetLinearDamping(); }

void Body::setAngularDamping(float damping)
{
	checkNotNegative(damping, "damping");
	changeBody(*this)->getMotion()->SetAngularDamping(damping);
}

float Body::getAngularDamping() const { return getBody(*this)->getMotion()->GetAngularDamping(); }

void Body::setGravityScale(float scale)
{
	checkFinite(scale, "gravity scale");
	BodyObject *body = changeBody(*this);
	body->getMotion()->SetGravityFactor(scale);
	getInterface(body).ActivateBody(body->id);
}

float Body::getGravityScale() const { return getBody(*this)->getMotion()->GetGravityFactor(); }

void checkLockedAxes(Axes position, Axes rotation)
{
	Axes all{true, true, true};
	if (position == all && rotation == all)
		throw love::Exception("At least one axis of a body must not be locked.");
}

void Body::setLockedAxes(Axes position, Axes rotation)
{
	checkLockedAxes(position, rotation);
	BodyObject *body = changeBody(*this);
	body->lockedPosition = position;
	body->lockedRotation = rotation;
	body->updateMass();
	// This removes the velocity along axes that are locked.
	setLinearVelocity(getLinearVelocity());
	setAngularVelocity(getAngularVelocity());
}

Axes Body::getLockedPosition() const { return getBody(*this)->lockedPosition; }
Axes Body::getLockedRotation() const { return getBody(*this)->lockedRotation; }

void Body::setSensor(bool sensor)
{
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	body->body->SetIsSensor(sensor);
	body->body->SetCollideKinematicVsNonDynamic(sensor);
	getInterface(body).InvalidateContactCache(body->id);
	getInterface(body).ActivateBody(body->id);
	body->setChanged();
}

bool Body::isSensor() const { return getBody(*this)->body->IsSensor(); }

void Body::setBullet(bool bullet)
{
	BodyObject *body = changeBody(*this);
	getInterface(body).SetMotionQuality(body->id, bullet ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete);
}

bool Body::isBullet() const { return getBody(*this)->getMotion()->GetMotionQuality() == JPH::EMotionQuality::LinearCast; }

void Body::setAwake(bool awake)
{
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	if (awake)
		getInterface(body).ActivateBody(body->id);
	else
		getInterface(body).DeactivateBody(body->id);
}

bool Body::isAwake() const { return getBody(*this)->body->IsActive(); }

void Body::setSleepingAllowed(bool allow)
{
	BodyObject *body = changeBody(*this);
	checkNotCharacter(body);
	body->body->SetAllowSleeping(allow);
	if (!allow)
		getInterface(body).ActivateBody(body->id);
}

bool Body::isSleepingAllowed() const { return getBody(*this)->body->GetAllowSleeping(); }

void Body::setFilterData(const FilterData &data)
{
	BodyObject *body = changeBody(*this);
	JPH::ObjectLayer layer = toLayer(data, !body->body->IsStatic(), body->shape->shape);
	getInterface(body).SetObjectLayer(body->id, layer);
	getInterface(body).ActivateBody(body->id);
	body->setChanged();
	if (body->character)
		body->character->layer = layer;
}

FilterData Body::getFilterData() const { return toFilterData(getBody(*this)->body->GetObjectLayer()); }

bool Body::isTouching(const Body &other) const
{
	const std::vector<BodyObject *> &touching = getBody(*this)->touching;
	return std::find(touching.begin(), touching.end(), getBody(other)) != touching.end();
}

std::vector<Body> Body::getTouchingBodies() const { return wrapAll<Body>(getBody(*this)->touching); }
std::vector<Joint> Body::getJoints() const { return wrapAll<Joint>(getBody(*this)->joints); }
void Body::setUserData(std::any data) { getBody(*this)->userData.swap(data); }
const std::any &Body::getUserData() const { return getBody(*this)->userData; }

Body newBody(const World &world, const Shape &shape, const BodySettings &settings)
{
	return wrap<Body>(changeWorld(world)->add(getShape(shape), settings));
}

Body newBody(const World &world, const Shape &shape, BodyType type, Vec3 position, const Quat &rotation)
{
	BodySettings settings;
	settings.type = type;
	settings.position = position;
	settings.rotation = rotation;
	return newBody(world, shape, settings);
}

}
}
