#pragma once

#include "core.h"

#include <any>
#include <functional>
#include <optional>

namespace fervor
{
namespace physics
{

enum class BodyType
{
	Static = 1, Dynamic, Kinematic,
};
FERVOR_ENUM(BodyType);

enum class ShapeType
{
	Circle = 1, Polygon, Edge, Chain,
};
FERVOR_ENUM(ShapeType);

enum class JointType
{
	Distance = 1, Revolute, Prismatic, Mouse, Pulley, Gear, Friction, Weld, Wheel, Rope, Motor,
};
FERVOR_ENUM(JointType);

class World;
class Shape;
class Joint;
class Contact;

struct MassData
{
	Vec2 center;
	float mass = 0;
	float inertia = 0;
};

struct KinematicState
{
	Vec2 position;
	float angle = 0;
	Vec2 linearVelocity;
	float angularVelocity = 0;
};

struct BoundingBox
{
	Vec2 min;
	Vec2 max;
};

struct RayCastOutput
{
	Vec2 normal;
	float fraction = 0;
};

// Categories are bit masks. Shapes with the same nonzero group always collide if
// the group is positive, and never if it is negative.
struct FilterData
{
	uint16_t categories = 1;
	uint16_t collidesWith = 0xFFFF;
	int group = 0;
};

struct Transform
{
	Vec2 position;
	float angle = 0;
};

// Bodies, shapes and joints belong to the world, which keeps them alive until
// they are destroyed. Using a destroyed object throws.
class FERVOR_API Body : public Object
{
public:
	void destroy();
	bool isDestroyed() const;
	World getWorld() const;

	void setPosition(float x, float y);
	Vec2 getPosition() const;
	void setX(float x);
	float getX() const;
	void setY(float y);
	float getY() const;
	void setAngle(float angle);
	float getAngle() const;
	void setTransform(const Transform &transform);
	Transform getTransform() const;
	Vec2 getWorldCenter() const;
	Vec2 getLocalCenter() const;

	void setLinearVelocity(float x, float y);
	Vec2 getLinearVelocity() const;
	Vec2 getLinearVelocityFromWorldPoint(Vec2 point) const;
	Vec2 getLinearVelocityFromLocalPoint(Vec2 point) const;
	void setAngularVelocity(float velocity);
	void setKinematicState(const KinematicState &state);
	KinematicState getKinematicState() const;
	float getAngularVelocity() const;

	void applyForce(float fx, float fy);
	void applyForce(float fx, float fy, float x, float y);
	void applyTorque(float torque);
	void applyLinearImpulse(float ix, float iy);
	void applyLinearImpulse(float ix, float iy, float x, float y);
	void applyAngularImpulse(float impulse);

	void setMass(float mass);
	float getMass() const;
	void setInertia(float inertia);
	float getInertia() const;
	void setMassData(const MassData &data);
	MassData getMassData() const;
	void resetMassData();
	bool hasCustomMassData() const;

	void setLinearDamping(float damping);
	float getLinearDamping() const;
	void setAngularDamping(float damping);
	float getAngularDamping() const;
	void setGravityScale(float scale);
	float getGravityScale() const;

	void setType(BodyType type);
	BodyType getType() const;
	// Bullets do not pass through other moving bodies at high speeds.
	void setBullet(bool bullet);
	bool isBullet() const;
	void setEnabled(bool enable);
	bool isEnabled() const;
	void setAwake(bool awake);
	bool isAwake() const;
	void setSleepingAllowed(bool allow);
	bool isSleepingAllowed() const;
	void setFixedRotation(bool fixed);
	bool isFixedRotation() const;

	Vec2 getWorldPoint(Vec2 local) const;
	Vec2 getWorldVector(Vec2 local) const;
	std::vector<Vec2> getWorldPoints(const std::vector<Vec2> &local) const;
	Vec2 getLocalPoint(Vec2 world) const;
	Vec2 getLocalVector(Vec2 world) const;
	std::vector<Vec2> getLocalPoints(const std::vector<Vec2> &world) const;

	bool isTouching(const Body &other) const;
	// Returns the first shape, or an empty handle if there is none.
	Shape getShape() const;
	std::vector<Shape> getShapes() const;
	std::vector<Joint> getJoints() const;
	std::vector<Contact> getContacts() const;

	void setUserData(std::any data);
	const std::any &getUserData() const;
};

// A shape gives a body its geometry. Some properties have an index for a child
// shape, which only chain shapes have more than one of.
class FERVOR_API Shape : public Object
{
public:
	ShapeType getType() const;
	void destroy();
	bool isDestroyed() const;
	Body getBody() const;

	// Converts to a specific type, such as CircleShape. Returns an empty handle
	// if the shape has another type.
	template <typename T>
	T as() const
	{
		T shape;
		if (getType() == T::TYPE)
			static_cast<Object &>(shape) = *this;
		return shape;
	}

	void setFriction(float friction);
	float getFriction() const;
	void setRestitution(float restitution);
	float getRestitution() const;
	void setDensity(float density);
	float getDensity() const;
	// Sensors detect collisions without responding to them.
	void setSensor(bool sensor);
	bool isSensor() const;

	void setCategory(uint16_t categories);
	uint16_t getCategory() const;
	// The mask has the categories that the shape does not collide with.
	void setMask(uint16_t categories);
	uint16_t getMask() const;
	void setGroupIndex(int group);
	int getGroupIndex() const;
	void setFilterData(const FilterData &data);
	FilterData getFilterData() const;

	float getRadius() const;
	int getChildCount() const;
	bool testPoint(Vec2 point) const;
	std::optional<RayCastOutput> rayCast(Vec2 from, Vec2 to, float maxFraction = 1, int child = 0) const;
	BoundingBox getBoundingBox(int child = 0) const;
	MassData getMassData() const;

	// These use a different transform than the one of the shape's body.
	bool testPoint(const Transform &transform, Vec2 point) const;
	std::optional<RayCastOutput> rayCast(const Transform &transform, Vec2 from, Vec2 to, float maxFraction = 1, int child = 0) const;
	BoundingBox computeAABB(const Transform &transform, int child = 0) const;
	MassData computeMass(float density) const;

	void setUserData(std::any data);
	const std::any &getUserData() const;
};

class FERVOR_API CircleShape : public Shape
{
public:
	static constexpr ShapeType TYPE = ShapeType::Circle;
	void setRadius(float radius);
	void setPoint(float x, float y);
	Vec2 getPoint() const;
};

class FERVOR_API PolygonShape : public Shape
{
public:
	static constexpr ShapeType TYPE = ShapeType::Polygon;
	std::vector<Vec2> getPoints() const;
	bool validate() const;
};

class FERVOR_API EdgeShape : public Shape
{
public:
	static constexpr ShapeType TYPE = ShapeType::Edge;
	std::vector<Vec2> getPoints() const;
	void setPreviousVertex(float x, float y);
	Vec2 getPreviousVertex() const;
	void setNextVertex(float x, float y);
	Vec2 getNextVertex() const;
};

class FERVOR_API ChainShape : public Shape
{
public:
	static constexpr ShapeType TYPE = ShapeType::Chain;
	int getVertexCount() const;
	Vec2 getPoint(int index) const;
	std::vector<Vec2> getPoints() const;
	EdgeShape getChildEdge(int index) const;
	void setPreviousVertex(float x, float y);
	Vec2 getPreviousVertex() const;
	void setNextVertex(float x, float y);
	Vec2 getNextVertex() const;
};

class FERVOR_API Joint : public Object
{
public:
	JointType getType() const;
	void destroy();
	bool isDestroyed() const;
	Body getBodyA() const;
	Body getBodyB() const;

	// Converts to a specific type, such as MouseJoint. Returns an empty handle
	// if the joint has another type.
	template <typename T>
	T as() const
	{
		T joint;
		if (getType() == T::TYPE)
			static_cast<Object &>(joint) = *this;
		return joint;
	}

	Vec2 getAnchorA() const;
	Vec2 getAnchorB() const;
	Vec2 getReactionForce(float inverseDt) const;
	float getReactionTorque(float inverseDt) const;
	bool getCollideConnected() const;

	void setUserData(std::any data);
	const std::any &getUserData() const;
};

class FERVOR_API DistanceJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Distance;
	void setLength(float length);
	float getLength() const;
	void setStiffness(float stiffness);
	float getStiffness() const;
	void setDamping(float damping);
	float getDamping() const;
};

class FERVOR_API RevoluteJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Revolute;
	float getJointAngle() const;
	float getJointSpeed() const;
	void setMotorEnabled(bool enable);
	bool isMotorEnabled() const;
	void setMaxMotorTorque(float torque);
	float getMaxMotorTorque() const;
	void setMotorSpeed(float speed);
	float getMotorSpeed() const;
	float getMotorTorque(float inverseDt) const;
	void setLimitsEnabled(bool enable);
	bool areLimitsEnabled() const;
	void setLimits(float lower, float upper);
	void setLowerLimit(float limit);
	void setUpperLimit(float limit);
	float getLowerLimit() const;
	float getUpperLimit() const;
	float getReferenceAngle() const;
};

class FERVOR_API PrismaticJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Prismatic;
	float getJointTranslation() const;
	float getJointSpeed() const;
	void setMotorEnabled(bool enable);
	bool isMotorEnabled() const;
	void setMaxMotorForce(float force);
	float getMaxMotorForce() const;
	void setMotorSpeed(float speed);
	float getMotorSpeed() const;
	float getMotorForce(float inverseDt) const;
	void setLimitsEnabled(bool enable);
	bool areLimitsEnabled() const;
	void setLimits(float lower, float upper);
	void setLowerLimit(float limit);
	void setUpperLimit(float limit);
	float getLowerLimit() const;
	float getUpperLimit() const;
	Vec2 getAxis() const;
	float getReferenceAngle() const;
};

class FERVOR_API MouseJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Mouse;
	void setTarget(float x, float y);
	Vec2 getTarget() const;
	void setMaxForce(float force);
	float getMaxForce() const;
	void setStiffness(float stiffness);
	float getStiffness() const;
	void setDamping(float damping);
	float getDamping() const;
};

class FERVOR_API PulleyJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Pulley;
	Vec2 getGroundAnchorA() const;
	Vec2 getGroundAnchorB() const;
	float getLengthA() const;
	float getLengthB() const;
	float getRatio() const;
};

class FERVOR_API GearJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Gear;
	void setRatio(float ratio);
	float getRatio() const;
	Joint getJointA() const;
	Joint getJointB() const;
};

class FERVOR_API FrictionJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Friction;
	void setMaxForce(float force);
	float getMaxForce() const;
	void setMaxTorque(float torque);
	float getMaxTorque() const;
};

class FERVOR_API WeldJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Weld;
	void setStiffness(float stiffness);
	float getStiffness() const;
	void setDamping(float damping);
	float getDamping() const;
	float getReferenceAngle() const;
};

class FERVOR_API WheelJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Wheel;
	float getJointTranslation() const;
	float getJointSpeed() const;
	void setMotorEnabled(bool enable);
	bool isMotorEnabled() const;
	void setMotorSpeed(float speed);
	float getMotorSpeed() const;
	void setMaxMotorTorque(float torque);
	float getMaxMotorTorque() const;
	float getMotorTorque(float inverseDt) const;
	void setStiffness(float stiffness);
	float getStiffness() const;
	void setDamping(float damping);
	float getDamping() const;
	Vec2 getAxis() const;
};

class FERVOR_API RopeJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Rope;
	void setMaxLength(float length);
	float getMaxLength() const;
};

class FERVOR_API MotorJoint : public Joint
{
public:
	static constexpr JointType TYPE = JointType::Motor;
	void setLinearOffset(float x, float y);
	Vec2 getLinearOffset() const;
	void setAngularOffset(float offset);
	float getAngularOffset() const;
	void setMaxForce(float force);
	float getMaxForce() const;
	void setMaxTorque(float torque);
	float getMaxTorque() const;
	void setCorrectionFactor(float factor);
	float getCorrectionFactor() const;
};

// A collision between two shapes. Contacts become invalid when the shapes no
// longer overlap, and using an invalid contact throws.
class FERVOR_API Contact : public Object
{
public:
	bool isValid() const;
	std::vector<Vec2> getPositions() const;
	Vec2 getNormal() const;
	std::pair<Shape, Shape> getShapes() const;
	std::pair<int, int> getChildren() const;
	bool isTouching() const;

	// Changes only last for one time step when made in a pre-solve callback.
	void setEnabled(bool enable);
	bool isEnabled() const;
	void setFriction(float friction);
	float getFriction() const;
	void resetFriction();
	void setRestitution(float restitution);
	float getRestitution() const;
	void resetRestitution();
	void setTangentSpeed(float speed);
	float getTangentSpeed() const;
};

struct ContactImpulse
{
	float normal = 0;
	float tangent = 0;
};

struct RayCastHit
{
	Shape shape;
	Vec2 point;
	Vec2 normal;
	float fraction = 0;
};

using ContactCallback = std::function<void(const Shape &a, const Shape &b, Contact &contact)>;
using PostSolveCallback = std::function<void(const Shape &a, const Shape &b, Contact &contact, const std::vector<ContactImpulse> &impulses)>;

// Objects cannot be created in these callbacks. Objects that are destroyed in
// any callback of a world stay valid until the world is done with it. Exceptions
// are thrown by the function that caused the callback, like World::update.
struct WorldCallbacks
{
	ContactCallback beginContact;
	ContactCallback endContact;
	ContactCallback preSolve;
	PostSolveCallback postSolve;
};

class FERVOR_API World : public Object
{
public:
	// Bodies that are destroyed in callbacks are removed after the update.
	void update(double dt, int velocityIterations = 8, int positionIterations = 3);
	void destroy();
	bool isDestroyed() const;
	bool isLocked() const;

	void setCallbacks(const WorldCallbacks &callbacks);
	// The filter returns whether two shapes should collide.
	void setContactFilter(const std::function<bool(const Shape &a, const Shape &b)> &filter);

	void setGravity(float x, float y);
	Vec2 getGravity() const;
	void translateOrigin(float x, float y);
	void setSleepingAllowed(bool allow);
	bool isSleepingAllowed() const;

	int getBodyCount() const;
	int getJointCount() const;
	int getContactCount() const;
	std::vector<Body> getBodies() const;
	std::vector<Joint> getJoints() const;
	std::vector<Contact> getContacts() const;

	// The callback returns whether to continue.
	void queryShapesInArea(const BoundingBox &area, const std::function<bool(const Shape &shape)> &callback) const;
	std::vector<Shape> getShapesInArea(const BoundingBox &area, uint16_t categories = 0xFFFF) const;
	// The callback returns the fraction at which to clip the ray. A value of 1
	// continues, 0 stops, and -1 ignores the shape.
	void rayCast(Vec2 from, Vec2 to, const std::function<float(const RayCastHit &hit)> &callback) const;
	std::optional<RayCastHit> rayCastAny(Vec2 from, Vec2 to, uint16_t categories = 0xFFFF) const;
	std::optional<RayCastHit> rayCastClosest(Vec2 from, Vec2 to, uint16_t categories = 0xFFFF) const;
};

// The number of pixels per meter, which should be set before creating objects.
FERVOR_API void setMeter(float scale);
FERVOR_API float getMeter();

FERVOR_API World newWorld(float gravityX = 0, float gravityY = 0, bool allowSleep = true);
FERVOR_API Body newBody(const World &world, float x = 0, float y = 0, BodyType type = BodyType::Static);
FERVOR_API Body newCircleBody(const World &world, BodyType type, float x, float y, float radius);
FERVOR_API Body newRectangleBody(const World &world, BodyType type, float x, float y, float width, float height, float angle = 0);
FERVOR_API Body newPolygonBody(const World &world, BodyType type, const std::vector<Vec2> &points);
FERVOR_API Body newEdgeBody(const World &world, BodyType type, Vec2 a, Vec2 b);
FERVOR_API Body newEdgeBody(const World &world, BodyType type, Vec2 a, Vec2 b, Vec2 previous, Vec2 next);
FERVOR_API Body newChainBody(const World &world, BodyType type, bool loop, const std::vector<Vec2> &points);

// Positions of shapes are relative to the body.
FERVOR_API CircleShape newCircleShape(const Body &body, float radius);
FERVOR_API CircleShape newCircleShape(const Body &body, float x, float y, float radius);
FERVOR_API PolygonShape newRectangleShape(const Body &body, float width, float height);
FERVOR_API PolygonShape newRectangleShape(const Body &body, float x, float y, float width, float height, float angle = 0);
FERVOR_API PolygonShape newPolygonShape(const Body &body, const std::vector<Vec2> &points);
FERVOR_API EdgeShape newEdgeShape(const Body &body, Vec2 a, Vec2 b);
// Only collides from one side, and connects smoothly to neighboring edges.
FERVOR_API EdgeShape newEdgeShape(const Body &body, Vec2 a, Vec2 b, Vec2 previous, Vec2 next);
FERVOR_API ChainShape newChainShape(const Body &body, bool loop, const std::vector<Vec2> &points);

// Anchors of joints are in world coordinates.
FERVOR_API DistanceJoint newDistanceJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected = false);
FERVOR_API MouseJoint newMouseJoint(const Body &body, float x, float y);
FERVOR_API RevoluteJoint newRevoluteJoint(const Body &a, const Body &b, Vec2 anchor, bool collideConnected = false);
FERVOR_API RevoluteJoint newRevoluteJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected = false, std::optional<float> referenceAngle = {});
FERVOR_API PrismaticJoint newPrismaticJoint(const Body &a, const Body &b, Vec2 anchor, Vec2 axis, bool collideConnected = false);
FERVOR_API PrismaticJoint newPrismaticJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, Vec2 axis, bool collideConnected = false, std::optional<float> referenceAngle = {});
FERVOR_API PulleyJoint newPulleyJoint(const Body &a, const Body &b, Vec2 groundAnchorA, Vec2 groundAnchorB, Vec2 anchorA, Vec2 anchorB, float ratio = 1, bool collideConnected = true);
FERVOR_API GearJoint newGearJoint(const Joint &a, const Joint &b, float ratio = 1, bool collideConnected = false);
FERVOR_API FrictionJoint newFrictionJoint(const Body &a, const Body &b, Vec2 anchor, bool collideConnected = false);
FERVOR_API FrictionJoint newFrictionJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected = false);
FERVOR_API WeldJoint newWeldJoint(const Body &a, const Body &b, Vec2 anchor, bool collideConnected = false);
FERVOR_API WeldJoint newWeldJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected = false, std::optional<float> referenceAngle = {});
FERVOR_API WheelJoint newWheelJoint(const Body &a, const Body &b, Vec2 anchor, Vec2 axis, bool collideConnected = false);
FERVOR_API WheelJoint newWheelJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, Vec2 axis, bool collideConnected = false);
FERVOR_API RopeJoint newRopeJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, float maxLength, bool collideConnected = false);
FERVOR_API MotorJoint newMotorJoint(const Body &a, const Body &b, float correctionFactor = 0.3f, bool collideConnected = false);

struct Distance
{
	float distance = 0;
	Vec2 pointA;
	Vec2 pointB;
};

FERVOR_API Distance getDistance(const Shape &a, const Shape &b);

struct Spring
{
	float stiffness = 0;
	float damping = 0;
};

struct Oscillation
{
	float frequency = 0;
	float dampingRatio = 0;
};

// These convert between two ways to describe a spring between bodies. An empty
// second body stands for the ground.
FERVOR_API Spring computeLinearStiffness(const Oscillation &oscillation, const Body &a, const Body &b = {});
FERVOR_API Oscillation computeLinearFrequency(const Spring &spring, const Body &a, const Body &b = {});
FERVOR_API Spring computeAngularStiffness(const Oscillation &oscillation, const Body &a, const Body &b = {});
FERVOR_API Oscillation computeAngularFrequency(const Spring &spring, const Body &a, const Body &b = {});

}
}
