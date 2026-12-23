#include "objects.h"

#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>

#include <cfloat>
#include <cmath>

namespace fervor
{
namespace physics3d
{

love::Type JointObject::type("Joint", &love::Object::type);

// Allows for the rounding of limits like pi.
static constexpr float MAX_ANGLE = JPH::JPH_PI + 1e-5f;

JointObject *getJoint(const Joint &handle)
{
	JointObject *joint = get<JointObject>(handle);
	if (!joint->world)
		throw love::Exception("Attempt to use a destroyed joint.");
	return joint;
}

JointObject *changeJoint(const Joint &handle)
{
	JointObject *joint = getJoint(handle);
	joint->world->checkUnlocked();
	return joint;
}

template <typename T>
static const T *getConstraint(const Joint &handle)
{
	return static_cast<const T *>(getJoint(handle)->constraint.GetPtr());
}

// Motors need a spring to reach their target.
static JPH::SpringSettings toMotorSpring(const Spring &spring)
{
	checkPositive(spring.frequency, "frequency");
	return toJolt(spring);
}

// Also wakes the bodies up.
template <typename T>
static T *changeConstraint(const Joint &handle)
{
	JointObject *joint = changeJoint(handle);
	joint->world->getInterface().ActivateConstraint(joint->constraint);
	return static_cast<T *>(joint->constraint.GetPtr());
}

static void checkInterval(Interval interval, float min, float max, const char *name)
{
	checkFinite(interval.min, name);
	checkFinite(interval.max, name);
	if (interval.min < min || interval.max > max || interval.min > interval.max)
		throw love::Exception("The %s is not valid.", name);
}

JointType Joint::getType() const { return get<JointObject>(*this)->jointType; }

void Joint::destroy()
{
	JointObject *joint = changeJoint(*this);
	joint->world->remove(joint);
}

bool Joint::isDestroyed() const { return !get<JointObject>(*this)->world; }
Body Joint::getBodyA() const { return wrap<Body>(getJoint(*this)->a); }
Body Joint::getBodyB() const { return wrap<Body>(getJoint(*this)->b); }
void Joint::setEnabled(bool enable) { changeConstraint<JPH::TwoBodyConstraint>(*this)->SetEnabled(enable); }
bool Joint::isEnabled() const { return getJoint(*this)->constraint->GetEnabled(); }

float Joint::getForce() const
{
	JointObject *joint = getJoint(*this);
	if (joint->stepTime <= 0 || !joint->constraint->GetEnabled())
		return 0;
	float impulse = 0;
	switch (joint->jointType)
	{
	case JointType::Fixed:
		impulse = getConstraint<JPH::FixedConstraint>(*this)->GetTotalLambdaPosition().Length();
		break;
	case JointType::Point:
		impulse = getConstraint<JPH::PointConstraint>(*this)->GetTotalLambdaPosition().Length();
		break;
	case JointType::Hinge:
		impulse = getConstraint<JPH::HingeConstraint>(*this)->GetTotalLambdaPosition().Length();
		break;
	case JointType::Slider:
	{
		JPH::Vector<2> lambda = getConstraint<JPH::SliderConstraint>(*this)->GetTotalLambdaPosition();
		impulse = std::sqrt(lambda[0] * lambda[0] + lambda[1] * lambda[1]);
		break;
	}
	case JointType::Distance:
		impulse = std::abs(getConstraint<JPH::DistanceConstraint>(*this)->GetTotalLambdaPosition());
		break;
	case JointType::SwingTwist:
		impulse = getConstraint<JPH::SwingTwistConstraint>(*this)->GetTotalLambdaPosition().Length();
		break;
	}
	return impulse / joint->stepTime;
}

void Joint::setUserData(std::any data) { getJoint(*this)->userData.swap(data); }
const std::any &Joint::getUserData() const { return getJoint(*this)->userData; }

float HingeJoint::getAngle() const { return getConstraint<JPH::HingeConstraint>(*this)->GetCurrentAngle(); }

void HingeJoint::setLimits(const std::optional<Interval> &limits, const Spring &spring)
{
	Interval interval = limits.value_or(Interval(-JPH::JPH_PI, JPH::JPH_PI));
	checkInterval(interval, -MAX_ANGLE, MAX_ANGLE, "limit");
	if (interval.min > 0 || interval.max < 0)
		throw love::Exception("The limits of a joint have to include 0.");
	JPH::SpringSettings settings = toJolt(spring);
	auto constraint = changeConstraint<JPH::HingeConstraint>(*this);
	constraint->SetLimits(std::max(interval.min, -JPH::JPH_PI), std::min(interval.max, JPH::JPH_PI));
	constraint->SetLimitsSpringSettings(settings);
}

std::optional<Interval> HingeJoint::getLimits() const
{
	auto constraint = getConstraint<JPH::HingeConstraint>(*this);
	if (!constraint->HasLimits())
		return {};
	return Interval(constraint->GetLimitsMin(), constraint->GetLimitsMax());
}

void HingeJoint::setMotorSpeed(float speed, float maxTorque)
{
	checkFinite(speed, "speed");
	checkNotNegative(maxTorque, "torque");
	auto constraint = changeConstraint<JPH::HingeConstraint>(*this);
	constraint->GetMotorSettings().SetTorqueLimit(maxTorque);
	constraint->SetTargetAngularVelocity(speed);
	constraint->SetMotorState(JPH::EMotorState::Velocity);
}

void HingeJoint::setMotorTarget(float angle, float maxTorque, const Spring &spring)
{
	checkFinite(angle, "angle");
	checkNotNegative(maxTorque, "torque");
	JPH::SpringSettings settings = toMotorSpring(spring);
	auto constraint = changeConstraint<JPH::HingeConstraint>(*this);
	constraint->GetMotorSettings().mSpringSettings = settings;
	constraint->GetMotorSettings().SetTorqueLimit(maxTorque);
	constraint->SetTargetAngle(angle);
	constraint->SetMotorState(JPH::EMotorState::Position);
}

void HingeJoint::stopMotor() { changeConstraint<JPH::HingeConstraint>(*this)->SetMotorState(JPH::EMotorState::Off); }
bool HingeJoint::isMotorEnabled() const { return getConstraint<JPH::HingeConstraint>(*this)->GetMotorState() != JPH::EMotorState::Off; }

void HingeJoint::setFriction(float torque)
{
	checkNotNegative(torque, "torque");
	changeConstraint<JPH::HingeConstraint>(*this)->SetMaxFrictionTorque(torque);
}

float HingeJoint::getFriction() const { return getConstraint<JPH::HingeConstraint>(*this)->GetMaxFrictionTorque(); }

float SliderJoint::getPosition() const { return getConstraint<JPH::SliderConstraint>(*this)->GetCurrentPosition(); }

void SliderJoint::setLimits(const std::optional<Interval> &limits, const Spring &spring)
{
	Interval interval = limits.value_or(Interval(-FLT_MAX, FLT_MAX));
	checkInterval(interval, -FLT_MAX, FLT_MAX, "limit");
	if (interval.min > 0 || interval.max < 0)
		throw love::Exception("The limits of a joint have to include 0.");
	JPH::SpringSettings settings = toJolt(spring);
	auto constraint = changeConstraint<JPH::SliderConstraint>(*this);
	constraint->SetLimits(interval.min, interval.max);
	constraint->SetLimitsSpringSettings(settings);
}

std::optional<Interval> SliderJoint::getLimits() const
{
	auto constraint = getConstraint<JPH::SliderConstraint>(*this);
	if (!constraint->HasLimits())
		return {};
	return Interval(constraint->GetLimitsMin(), constraint->GetLimitsMax());
}

void SliderJoint::setMotorSpeed(float speed, float maxForce)
{
	checkFinite(speed, "speed");
	checkNotNegative(maxForce, "force");
	auto constraint = changeConstraint<JPH::SliderConstraint>(*this);
	constraint->GetMotorSettings().SetForceLimit(maxForce);
	constraint->SetTargetVelocity(speed);
	constraint->SetMotorState(JPH::EMotorState::Velocity);
}

void SliderJoint::setMotorTarget(float position, float maxForce, const Spring &spring)
{
	checkFinite(position, "position");
	checkNotNegative(maxForce, "force");
	JPH::SpringSettings settings = toMotorSpring(spring);
	auto constraint = changeConstraint<JPH::SliderConstraint>(*this);
	constraint->GetMotorSettings().mSpringSettings = settings;
	constraint->GetMotorSettings().SetForceLimit(maxForce);
	constraint->SetTargetPosition(position);
	constraint->SetMotorState(JPH::EMotorState::Position);
}

void SliderJoint::stopMotor() { changeConstraint<JPH::SliderConstraint>(*this)->SetMotorState(JPH::EMotorState::Off); }
bool SliderJoint::isMotorEnabled() const { return getConstraint<JPH::SliderConstraint>(*this)->GetMotorState() != JPH::EMotorState::Off; }

void SliderJoint::setFriction(float force)
{
	checkNotNegative(force, "force");
	changeConstraint<JPH::SliderConstraint>(*this)->SetMaxFrictionForce(force);
}

float SliderJoint::getFriction() const { return getConstraint<JPH::SliderConstraint>(*this)->GetMaxFrictionForce(); }

void DistanceJoint::setDistance(Interval distance)
{
	checkInterval(distance, 0, FLT_MAX, "distance");
	changeConstraint<JPH::DistanceConstraint>(*this)->SetDistance(distance.min, distance.max);
}

Interval DistanceJoint::getDistance() const
{
	auto constraint = getConstraint<JPH::DistanceConstraint>(*this);
	return {constraint->GetMinDistance(), constraint->GetMaxDistance()};
}

void DistanceJoint::setSpring(const Spring &spring)
{
	JPH::SpringSettings settings = toJolt(spring);
	changeConstraint<JPH::DistanceConstraint>(*this)->SetLimitsSpringSettings(settings);
}

Spring DistanceJoint::getSpring() const
{
	const JPH::SpringSettings &settings = getConstraint<JPH::DistanceConstraint>(*this)->GetLimitsSpringSettings();
	return {settings.mFrequency, settings.mDamping};
}

static void checkSwingTwist(float &swing, Interval &twist)
{
	checkInterval({0, swing}, 0, MAX_ANGLE, "swing limit");
	checkInterval(twist, -MAX_ANGLE, MAX_ANGLE, "twist limit");
	swing = std::min(swing, JPH::JPH_PI);
	twist = {std::max(twist.min, -JPH::JPH_PI), std::min(twist.max, JPH::JPH_PI)};
}

void SwingTwistJoint::setLimits(float swing, Interval twist)
{
	checkSwingTwist(swing, twist);
	auto constraint = changeConstraint<JPH::SwingTwistConstraint>(*this);
	constraint->SetNormalHalfConeAngle(swing);
	constraint->SetPlaneHalfConeAngle(swing);
	constraint->SetTwistMinAngle(twist.min);
	constraint->SetTwistMaxAngle(twist.max);
}

float SwingTwistJoint::getSwingLimit() const { return getConstraint<JPH::SwingTwistConstraint>(*this)->GetNormalHalfConeAngle(); }

Interval SwingTwistJoint::getTwistLimits() const
{
	auto constraint = getConstraint<JPH::SwingTwistConstraint>(*this);
	return {constraint->GetTwistMinAngle(), constraint->GetTwistMaxAngle()};
}

void SwingTwistJoint::setFriction(float torque)
{
	checkNotNegative(torque, "torque");
	changeConstraint<JPH::SwingTwistConstraint>(*this)->SetMaxFrictionTorque(torque);
}

float SwingTwistJoint::getFriction() const { return getConstraint<JPH::SwingTwistConstraint>(*this)->GetMaxFrictionTorque(); }

template <typename T>
static T newJoint(const JPH::TwoBodyConstraintSettings &settings, const Body &a, const Body &b, bool collideConnected)
{
	BodyObject *bodyA = a ? changeBody(a) : nullptr;
	BodyObject *bodyB = changeBody(b);
	return wrap<T>(bodyB->world->add(T::TYPE, settings, bodyA, bodyB, collideConnected));
}

static JPH::Vec3 toAxis(Vec3 axis)
{
	checkFinite(axis, "axis");
	JPH::Vec3 v = toJolt(axis);
	if (v.LengthSq() < 1e-12f)
		throw love::Exception("The axis of a joint must not be zero.");
	return v.Normalized();
}

FixedJoint newFixedJoint(const Body &a, const Body &b, bool collideConnected)
{
	JPH::FixedConstraintSettings settings;
	settings.SetEmbedded();
	settings.mAutoDetectPoint = true;
	return newJoint<FixedJoint>(settings, a, b, collideConnected);
}

PointJoint newPointJoint(const Body &a, const Body &b, Vec3 anchor, bool collideConnected)
{
	checkFinite(anchor, "anchor");
	JPH::PointConstraintSettings settings;
	settings.SetEmbedded();
	settings.mPoint1 = settings.mPoint2 = toJolt(anchor);
	return newJoint<PointJoint>(settings, a, b, collideConnected);
}

HingeJoint newHingeJoint(const Body &a, const Body &b, Vec3 anchor, Vec3 axis, bool collideConnected)
{
	checkFinite(anchor, "anchor");
	JPH::HingeConstraintSettings settings;
	settings.SetEmbedded();
	settings.mPoint1 = settings.mPoint2 = toJolt(anchor);
	settings.mHingeAxis1 = settings.mHingeAxis2 = toAxis(axis);
	settings.mNormalAxis1 = settings.mNormalAxis2 = settings.mHingeAxis1.GetNormalizedPerpendicular();
	return newJoint<HingeJoint>(settings, a, b, collideConnected);
}

SliderJoint newSliderJoint(const Body &a, const Body &b, Vec3 axis, bool collideConnected)
{
	JPH::SliderConstraintSettings settings;
	settings.SetEmbedded();
	settings.mAutoDetectPoint = true;
	settings.SetSliderAxis(toAxis(axis));
	return newJoint<SliderJoint>(settings, a, b, collideConnected);
}

DistanceJoint newDistanceJoint(const Body &a, const Body &b, Vec3 anchorA, Vec3 anchorB, bool collideConnected)
{
	checkFinite(anchorA, "anchor");
	checkFinite(anchorB, "anchor");
	JPH::DistanceConstraintSettings settings;
	settings.SetEmbedded();
	settings.mPoint1 = toJolt(anchorA);
	settings.mPoint2 = toJolt(anchorB);
	return newJoint<DistanceJoint>(settings, a, b, collideConnected);
}

SwingTwistJoint newSwingTwistJoint(const Body &a, const Body &b, Vec3 anchor, Vec3 axis, float swing, Interval twist, bool collideConnected)
{
	checkFinite(anchor, "anchor");
	checkSwingTwist(swing, twist);
	JPH::SwingTwistConstraintSettings settings;
	settings.SetEmbedded();
	settings.mPosition1 = settings.mPosition2 = toJolt(anchor);
	settings.mTwistAxis1 = settings.mTwistAxis2 = toAxis(axis);
	settings.mPlaneAxis1 = settings.mPlaneAxis2 = settings.mTwistAxis1.GetNormalizedPerpendicular();
	settings.mNormalHalfConeAngle = settings.mPlaneHalfConeAngle = swing;
	settings.mTwistMinAngle = twist.min;
	settings.mTwistMaxAngle = twist.max;
	return newJoint<SwingTwistJoint>(settings, a, b, collideConnected);
}

}
}
