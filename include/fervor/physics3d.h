#pragma once

#include "math.h"

#include <any>
#include <functional>
#include <optional>

namespace fervor
{
// Physics in three dimensions. The units are meters, kilograms and seconds, and
// the Y axis points up. The results are the same on every platform if the same
// functions are called with the same values in the same order.
namespace physics3d
{

enum class BodyType
{
	Static = 1, Dynamic, Kinematic,
};
FERVOR_ENUM(BodyType);

enum class ShapeType
{
	Sphere = 1, Box, Capsule, Cylinder, ConvexHull, Compound, Mesh, HeightField,
};
FERVOR_ENUM(ShapeType);

enum class JointType
{
	Fixed = 1, Point, Hinge, Slider, Distance, SwingTwist,
};
FERVOR_ENUM(JointType);

class World;
class Joint;
class Character;

struct BoundingBox
{
	Vec3 min;
	Vec3 max;
};

struct Axes
{
	bool x = false, y = false, z = false;

	bool operator==(Axes a) const { return x == a.x && y == a.y && z == a.z; }
	bool operator!=(Axes a) const { return !(*this == a); }
};

// Categories are bit masks. Bodies with the same nonzero group always collide if
// the group is positive, and never if it is negative.
struct FilterData
{
	uint16_t categories = 1;
	uint16_t collidesWith = 0xFFFF;
	int16_t group = 0;
};

// The geometry of a body. Shapes cannot be changed, so any number of bodies can
// share one.
class FERVOR_API Shape : public Object
{
public:
	ShapeType getType() const;
	BoundingBox getBoundingBox() const;
	// These are 0 for meshes and height fields.
	float getVolume() const;
	float getMass() const;
	// Returns three points for each triangle of the surface, in counterclockwise
	// order when seen from outside. Round surfaces are approximated.
	std::vector<Vec3> getTriangles() const;
};

struct ShapePart
{
	Shape shape;
	Vec3 position;
	Quat rotation;
};

// The density of water, in kilograms per cubic meter.
constexpr float DEFAULT_DENSITY = 1000;

// The center of these shapes is at the origin. Capsules and cylinders are along
// the Y axis, and their height includes the round ends.
FERVOR_API Shape newSphereShape(float radius, float density = DEFAULT_DENSITY);
FERVOR_API Shape newBoxShape(Vec3 size, float density = DEFAULT_DENSITY);
FERVOR_API Shape newCapsuleShape(float radius, float height, float density = DEFAULT_DENSITY);
FERVOR_API Shape newCylinderShape(float radius, float height, float density = DEFAULT_DENSITY);
// Creates the smallest convex shape around at least four points.
FERVOR_API Shape newConvexHullShape(const std::vector<Vec3> &points, float density = DEFAULT_DENSITY);
FERVOR_API Shape newCompoundShape(const std::vector<ShapePart> &parts);

// Dynamic bodies cannot have these shapes, and bodies that have them do not detect
// each other. A mesh has three indices for each triangle, in counterclockwise
// order when seen from outside.
FERVOR_API Shape newMeshShape(const std::vector<Vec3> &vertices, const std::vector<uint32_t> &indices);
// Creates a terrain with one corner at the origin. The heights are in rows along
// the X axis, with the same number of rows and columns. The scale is the distance
// between them, and the factor for the heights.
FERVOR_API Shape newHeightFieldShape(const std::vector<float> &heights, Vec3 scale = {1, 1, 1});

struct BodySettings
{
	BodyType type = BodyType::Dynamic;
	Vec3 position;
	Quat rotation;
	Vec3 linearVelocity;
	Vec3 angularVelocity;
	// The density of the shape determines the mass if this is 0.
	float mass = 0;
	float friction = 0.2f;
	float restitution = 0;
	float linearDamping = 0.05f;
	float angularDamping = 0.05f;
	float gravityScale = 1;
	// The axes along which a body cannot move, and around which it cannot rotate.
	// Hinges have to be parallel to the axes that their bodies can rotate around.
	Axes lockedPosition;
	Axes lockedRotation;
	// Sensors detect collisions without responding to them.
	bool sensor = false;
	// Bullets do not pass through other bodies at high speeds.
	bool bullet = false;
	bool sleepingAllowed = true;
	FilterData filter;
};

// Bodies, joints and characters belong to the world, which keeps them alive until
// they are destroyed. Using a destroyed object throws.
class FERVOR_API Body : public Object
{
public:
	// Also destroys the joints of the body. If the body belongs to a character, this
	// destroys the character.
	void destroy();
	bool isDestroyed() const;
	World getWorld() const;
	// Returns the character that the body belongs to, or an empty handle.
	Character getCharacter() const;

	void setPosition(Vec3 position);
	Vec3 getPosition() const;
	void setRotation(const Quat &rotation);
	Quat getRotation() const;
	math::Transform getTransform() const;
	Vec3 getCenterOfMass() const;
	BoundingBox getBoundingBox() const;
	Vec3 getWorldPoint(Vec3 local) const;
	Vec3 getLocalPoint(Vec3 world) const;
	// Sets the velocity of a kinematic body so that it arrives after a time, which
	// should be the time of the next update. It pushes other bodies on the way.
	void moveTo(Vec3 position, const Quat &rotation, double dt);

	// Bodies cannot be faster than 500 meters per second.
	void setLinearVelocity(Vec3 velocity);
	Vec3 getLinearVelocity() const;
	void setAngularVelocity(Vec3 velocity);
	Vec3 getAngularVelocity() const;
	Vec3 getVelocityAt(Vec3 point) const;

	// These only affect dynamic bodies. Forces act during the next update, and
	// impulses change the velocity at once. Points are in world coordinates.
	void applyForce(Vec3 force);
	void applyForce(Vec3 force, Vec3 point);
	void applyTorque(Vec3 torque);
	void applyLinearImpulse(Vec3 impulse);
	void applyLinearImpulse(Vec3 impulse, Vec3 point);
	void applyAngularImpulse(Vec3 impulse);

	// Keeps the mass if it was set, and calculates it from the new shape otherwise.
	void setShape(const Shape &shape);
	Shape getShape() const;
	void setType(BodyType type);
	BodyType getType() const;
	void setMass(float mass);
	float getMass() const;
	void setFriction(float friction);
	float getFriction() const;
	void setRestitution(float restitution);
	float getRestitution() const;
	void setLinearDamping(float damping);
	float getLinearDamping() const;
	void setAngularDamping(float damping);
	float getAngularDamping() const;
	void setGravityScale(float scale);
	float getGravityScale() const;
	void setLockedAxes(Axes position, Axes rotation);
	Axes getLockedPosition() const;
	Axes getLockedRotation() const;
	void setSensor(bool sensor);
	bool isSensor() const;
	void setBullet(bool bullet);
	bool isBullet() const;
	void setAwake(bool awake);
	bool isAwake() const;
	void setSleepingAllowed(bool allow);
	bool isSleepingAllowed() const;
	void setFilterData(const FilterData &data);
	FilterData getFilterData() const;

	// Bodies touch from beginContact until endContact.
	bool isTouching(const Body &other) const;
	std::vector<Body> getTouchingBodies() const;
	std::vector<Joint> getJoints() const;

	void setUserData(std::any data);
	const std::any &getUserData() const;
};

// Describes a soft connection. It is rigid if the frequency is 0. A damping of 1
// stops oscillations as fast as possible.
struct Spring
{
	float frequency = 0;
	float damping = 0;
};

class FERVOR_API Joint : public Object
{
public:
	JointType getType() const;
	void destroy();
	bool isDestroyed() const;
	// The first body is empty if the joint attaches the second one to the world.
	Body getBodyA() const;
	Body getBodyB() const;

	// Converts to a specific type, such as HingeJoint. Returns an empty handle if
	// the joint has another type.
	template <typename T>
	T as() const
	{
		T joint;
		if (getType() == T::TYPE)
			static_cast<Object &>(joint) = *this;
		return joint;
	}

	void setEnabled(bool enable);
	bool isEnabled() const;
	// Returns the force that kept the bodies together in the last update, which can
	// be used to break joints. It does not include motors and limits.
	float getForce() const;

	void setUserData(std::any data);
	const std::any &getUserData() const;
};

class FERVOR_API FixedJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Fixed;
};

class FERVOR_API PointJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Point;
};

// Rotates around an axis. The angle is 0 when the joint is created.
class FERVOR_API HingeJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Hinge;
	float getAngle() const;
	// The minimum is in [-pi, 0] and the maximum is in [0, pi].
	void setLimits(const std::optional<Interval> &limits, const Spring &spring = {});
	std::optional<Interval> getLimits() const;
	// These drive the second body at a speed or to an angle, for which the frequency
	// must not be 0.
	void setMotorSpeed(float speed, float maxTorque);
	void setMotorTarget(float angle, float maxTorque, const Spring &spring = {2, 1});
	void stopMotor();
	bool isMotorEnabled() const;
	// The torque that slows the joint down while the motor is off.
	void setFriction(float torque);
	float getFriction() const;
};

// Moves along an axis without rotating. The position is 0 when the joint is
// created.
class FERVOR_API SliderJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Slider;
	float getPosition() const;
	// The minimum must not be positive, and the maximum must not be negative.
	void setLimits(const std::optional<Interval> &limits, const Spring &spring = {});
	std::optional<Interval> getLimits() const;
	void setMotorSpeed(float speed, float maxForce);
	void setMotorTarget(float position, float maxForce, const Spring &spring = {2, 1});
	void stopMotor();
	bool isMotorEnabled() const;
	void setFriction(float force);
	float getFriction() const;
};

class FERVOR_API DistanceJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Distance;
	void setDistance(Interval distance);
	Interval getDistance() const;
	void setSpring(const Spring &spring);
	Spring getSpring() const;
};

// Connects limbs, such as the arm and shoulder of a ragdoll.
class FERVOR_API SwingTwistJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::SwingTwist;
	// The angle by which the axis can swing, in [0, pi], and the angles by which the
	// second body can twist around it, in [-pi, pi].
	void setLimits(float swing, Interval twist);
	float getSwingLimit() const;
	Interval getTwistLimits() const;
	void setFriction(float torque);
	float getFriction() const;
};

struct CharacterSettings
{
	Vec3 position;
	float radius = 0.3f;
	float height = 1.8f;
	// Used for the weight on the ground.
	float mass = 70;
	// The force with which the character pushes other bodies.
	float maxStrength = 100;
	// The steepest slope that is still ground, in radians.
	float maxSlope = 0.87f;
	// The height of steps that the character walks up and down.
	float stepHeight = 0.4f;
	FilterData filter;
};

// Moves a player or another person. Characters slide along walls and walk up
// stairs, and nothing pushes them over. The position is the point between the feet.
class FERVOR_API Character : public Object
{
public:
	void destroy();
	bool isDestroyed() const;
	World getWorld() const;
	// Returns the body that queries, sensors and other bodies detect. It is slightly
	// smaller than the character and can only be moved with it.
	Body getBody() const;

	// Moves for a time at a velocity, which has to include falling and jumping. This
	// is usually called once before World::update.
	void move(Vec3 velocity, double dt);
	// Returns the velocity after collisions. The vertical part is that of the ground
	// while the character is on it.
	Vec3 getVelocity() const;
	// Moves somewhere else without collisions.
	void setPosition(Vec3 position);
	Vec3 getPosition() const;
	// Returns false if there is no space for a larger height.
	bool setHeight(float height);
	float getHeight() const;

	bool isOnGround() const;
	// These are 0 and empty in the air. Add the velocity of the ground to the one of
	// the character to make it stay on moving platforms.
	Vec3 getGroundNormal() const;
	Vec3 getGroundVelocity() const;
	Body getGroundBody() const;
};

// The start of a collision. The normal points from the first body to the second.
struct Contact
{
	Body a;
	Body b;
	Vec3 position;
	Vec3 normal;
	// The speed at which the bodies hit each other.
	float speed = 0;
};

// These are called at the end of World::update, so they can do everything except
// for updating the same world. If one throws, the remaining ones are called in the
// next update.
struct WorldCallbacks
{
	// Not called for bodies that a callback destroyed before.
	std::function<void(const Contact &contact)> beginContact;
	// Also called in the next update after a body was destroyed, which can then only
	// be compared to other bodies.
	std::function<void(const Body &a, const Body &b)> endContact;
};

struct RayCastHit
{
	Body body;
	Vec3 point;
	Vec3 normal;
	float fraction = 0;
	// The index of the part that was hit in a compound shape.
	int part = 0;
};

// Selects the bodies that a query finds.
struct QueryFilter
{
	uint16_t categories = 0xFFFF;
	std::vector<Body> ignored;
	bool sensors = false;
};

struct WorldSettings
{
	Vec3 gravity = {0, -9.81f, 0};
	int maxBodies = 8192;
	int maxContacts = 16384;
};

class FERVOR_API World : public Object
{
public:
	// Large times are divided into up to 50 steps, for which 1 / 60 seconds is a good
	// size. If the number of steps is 0 it is chosen automatically, up to 10. Throws
	// if there are more contacts than the world can have. Several worlds can be
	// updated in different threads, but they take turns.
	void update(double dt, int steps = 0);
	void destroy();
	bool isDestroyed() const;

	void setCallbacks(const WorldCallbacks &callbacks);
	// The filter returns whether two bodies should collide. It can only read from the
	// two bodies, is not asked again while they touch, and does not affect
	// Character::move. Updates with a filter do not use several threads, so prefer
	// FilterData.
	void setContactFilter(const std::function<bool(const Body &a, const Body &b)> &filter);

	void setGravity(Vec3 gravity);
	Vec3 getGravity() const;
	int getBodyCount() const;
	int getAwakeBodyCount() const;
	std::vector<Body> getBodies() const;
	std::vector<Joint> getJoints() const;
	std::vector<Character> getCharacters() const;

	// Returns the closest hit. Rays that start inside of a body hit it at once.
	std::optional<RayCastHit> rayCast(Vec3 from, Vec3 to, const QueryFilter &filter = {}) const;
	// Returns all hits in the order of their distance.
	std::vector<RayCastHit> rayCastAll(Vec3 from, Vec3 to, const QueryFilter &filter = {}) const;
	// Moves a shape instead of a point. Meshes and height fields cannot be moved.
	std::optional<RayCastHit> shapeCast(const Shape &shape, Vec3 from, Vec3 to, const Quat &rotation = {}, const QueryFilter &filter = {}) const;
	std::vector<Body> getBodiesInShape(const Shape &shape, Vec3 position, const Quat &rotation = {}, const QueryFilter &filter = {}) const;
	// Returns the bodies with a bounding box that touches the area.
	std::vector<Body> getBodiesInArea(const BoundingBox &area, const QueryFilter &filter = {}) const;
};

FERVOR_API World newWorld(const WorldSettings &settings = {});
FERVOR_API Body newBody(const World &world, const Shape &shape, const BodySettings &settings = {});
FERVOR_API Body newBody(const World &world, const Shape &shape, BodyType type, Vec3 position, const Quat &rotation = {});
FERVOR_API Character newCharacter(const World &world, const CharacterSettings &settings = {});

// The first body can be empty, which attaches the second one to the world. Anchors
// and axes are in world coordinates.
FERVOR_API FixedJoint newFixedJoint(const Body &a, const Body &b, bool collideConnected = false);
FERVOR_API PointJoint newPointJoint(const Body &a, const Body &b, Vec3 anchor, bool collideConnected = false);
FERVOR_API HingeJoint newHingeJoint(const Body &a, const Body &b, Vec3 anchor, Vec3 axis, bool collideConnected = false);
FERVOR_API SliderJoint newSliderJoint(const Body &a, const Body &b, Vec3 axis, bool collideConnected = false);
FERVOR_API DistanceJoint newDistanceJoint(const Body &a, const Body &b, Vec3 anchorA, Vec3 anchorB, bool collideConnected = false);
FERVOR_API SwingTwistJoint newSwingTwistJoint(const Body &a, const Body &b, Vec3 anchor, Vec3 axis, float swing, Interval twist, bool collideConnected = false);

}
}
