#include "internal.h"

#include "fervor/physics.h"

#include "physics/box2d/Contact.h"
#include "physics/box2d/Physics.h"
#include "physics/box2d/World.h"

namespace fervor
{
namespace physics
{

namespace lp = love::physics::box2d;

static lp::Physics *instance()
{
	return getModule<lp::Physics>(love::Module::M_PHYSICS, "physics");
}

static Vec2 toVec2(const b2Vec2 &v) { return {v.x, v.y}; }
static b2Vec2 toB2(Vec2 v) { return b2Vec2(v.x, v.y); }
static BoundingBox toBox(const b2AABB &box) { return {toVec2(box.lowerBound), toVec2(box.upperBound)}; }
static MassData toMassData(const b2MassData &data) { return {toVec2(data.center), data.mass, data.I}; }

static b2AABB toB2(const BoundingBox &box)
{
	b2AABB aabb;
	aabb.lowerBound = toB2(box.min);
	aabb.upperBound = toB2(box.max);
	return aabb;
}

static std::vector<Vec2> toVec2s(const std::vector<b2Vec2> &points)
{
	std::vector<Vec2> result;
	for (const b2Vec2 &point : points)
		result.push_back(toVec2(point));
	return result;
}

static lp::Body *body(const Body &handle)
{
	lp::Body *b = get<lp::Body>(handle);
	if (!b->body)
		throw love::Exception("Attempt to use a destroyed body.");
	return b;
}

static lp::World *world(const World &handle)
{
	lp::World *w = get<lp::World>(handle);
	if (!w->isValid())
		throw love::Exception("Attempt to use a destroyed world.");
	return w;
}

static lp::Contact *contact(const Contact &handle)
{
	lp::Contact *c = get<lp::Contact>(handle);
	if (!c->isValid())
		throw love::Exception("Attempt to use an invalid contact.");
	return c;
}

// The functions of LOVE's shapes check whether the shape was destroyed.
template <typename T = lp::Shape>
static T *shape(const Shape &handle)
{
	return static_cast<T *>(get<lp::Shape>(handle));
}

template <typename T = lp::Joint>
static T *joint(const Joint &handle)
{
	lp::Joint *j = get<lp::Joint>(handle);
	if (!j->isValid())
		throw love::Exception("Attempt to use a destroyed joint.");
	return static_cast<T *>(j);
}

// Body.

void Body::destroy() { body(*this)->destroy(); }
bool Body::isDestroyed() const { return !get<lp::Body>(*this)->body; }
World Body::getWorld() const { return wrap<World>(body(*this)->getWorld()); }
void Body::setPosition(float x, float y) { body(*this)->setPosition(x, y); }

template <typename Getter>
static Vec2 getVec2(Getter getter)
{
	Vec2 v;
	getter(v.x, v.y);
	return v;
}

Vec2 Body::getPosition() const { return getVec2([&](float &x, float &y) { body(*this)->getPosition(x, y); }); }
void Body::setX(float x) { body(*this)->setX(x); }
float Body::getX() const { return body(*this)->getX(); }
void Body::setY(float y) { body(*this)->setY(y); }
float Body::getY() const { return body(*this)->getY(); }
void Body::setKinematicState(const KinematicState &state)
{
	body(*this)->setKinematicState(toB2(state.position), state.angle, toB2(state.linearVelocity), state.angularVelocity);
}

KinematicState Body::getKinematicState() const
{
	b2Vec2 position, velocity;
	KinematicState state;
	body(*this)->getKinematicState(position, state.angle, velocity, state.angularVelocity);
	state.position = toVec2(position);
	state.linearVelocity = toVec2(velocity);
	return state;
}

void Body::setAngle(float angle) { body(*this)->setAngle(angle); }
float Body::getAngle() const { return body(*this)->getAngle(); }

void Body::setTransform(const Transform &transform)
{
	setPosition(transform.position.x, transform.position.y);
	setAngle(transform.angle);
}

Transform Body::getTransform() const { return {getPosition(), getAngle()}; }
Vec2 Body::getWorldCenter() const { return getVec2([&](float &x, float &y) { body(*this)->getWorldCenter(x, y); }); }
Vec2 Body::getLocalCenter() const { return getVec2([&](float &x, float &y) { body(*this)->getLocalCenter(x, y); }); }

void Body::setLinearVelocity(float x, float y) { body(*this)->setLinearVelocity(x, y); }
Vec2 Body::getLinearVelocity() const { return getVec2([&](float &x, float &y) { body(*this)->getLinearVelocity(x, y); }); }

Vec2 Body::getLinearVelocityFromWorldPoint(Vec2 p) const
{
	return getVec2([&](float &x, float &y) { body(*this)->getLinearVelocityFromWorldPoint(p.x, p.y, x, y); });
}

Vec2 Body::getLinearVelocityFromLocalPoint(Vec2 p) const
{
	return getVec2([&](float &x, float &y) { body(*this)->getLinearVelocityFromLocalPoint(p.x, p.y, x, y); });
}

void Body::setAngularVelocity(float velocity) { body(*this)->setAngularVelocity(velocity); }
float Body::getAngularVelocity() const { return body(*this)->getAngularVelocity(); }

void Body::applyForce(float fx, float fy) { body(*this)->applyForce(fx, fy, true); }
void Body::applyForce(float fx, float fy, float x, float y) { body(*this)->applyForce(fx, fy, x, y, true); }
void Body::applyTorque(float torque) { body(*this)->applyTorque(torque, true); }
void Body::applyLinearImpulse(float ix, float iy) { body(*this)->applyLinearImpulse(ix, iy, true); }
void Body::applyLinearImpulse(float ix, float iy, float x, float y) { body(*this)->applyLinearImpulse(ix, iy, x, y, true); }
void Body::applyAngularImpulse(float impulse) { body(*this)->applyAngularImpulse(impulse, true); }

void Body::setMass(float mass) { body(*this)->setMass(mass); }
float Body::getMass() const { return body(*this)->getMass(); }
void Body::setInertia(float inertia) { body(*this)->setInertia(inertia); }
float Body::getInertia() const { return body(*this)->getInertia(); }
void Body::setMassData(const MassData &d) { body(*this)->setMassData(d.center.x, d.center.y, d.mass, d.inertia); }
MassData Body::getMassData() const { return toMassData(body(*this)->getMassData()); }
void Body::resetMassData() { body(*this)->resetMassData(); }
bool Body::hasCustomMassData() const { return body(*this)->hasCustomMassData(); }

void Body::setLinearDamping(float damping) { body(*this)->setLinearDamping(damping); }
float Body::getLinearDamping() const { return body(*this)->getLinearDamping(); }
void Body::setAngularDamping(float damping) { body(*this)->setAngularDamping(damping); }
float Body::getAngularDamping() const { return body(*this)->getAngularDamping(); }
void Body::setGravityScale(float scale) { body(*this)->setGravityScale(scale); }
float Body::getGravityScale() const { return body(*this)->getGravityScale(); }

void Body::setType(BodyType type) { body(*this)->setType(convert<lp::Body::Type>(type)); }
BodyType Body::getType() const { return convert<BodyType>(body(*this)->getType()); }
void Body::setBullet(bool bullet) { body(*this)->setBullet(bullet); }
bool Body::isBullet() const { return body(*this)->isBullet(); }
void Body::setEnabled(bool enable) { body(*this)->setEnabled(enable); }
bool Body::isEnabled() const { return body(*this)->isEnabled(); }
void Body::setAwake(bool awake) { body(*this)->setAwake(awake); }
bool Body::isAwake() const { return body(*this)->isAwake(); }
void Body::setSleepingAllowed(bool allow) { body(*this)->setSleepingAllowed(allow); }
bool Body::isSleepingAllowed() const { return body(*this)->isSleepingAllowed(); }
void Body::setFixedRotation(bool fixed) { body(*this)->setFixedRotation(fixed); }
bool Body::isFixedRotation() const { return body(*this)->isFixedRotation(); }

Vec2 Body::getWorldPoint(Vec2 p) const { return getVec2([&](float &x, float &y) { body(*this)->getWorldPoint(p.x, p.y, x, y); }); }
Vec2 Body::getWorldVector(Vec2 v) const { return getVec2([&](float &x, float &y) { body(*this)->getWorldVector(v.x, v.y, x, y); }); }
Vec2 Body::getLocalPoint(Vec2 p) const { return getVec2([&](float &x, float &y) { body(*this)->getLocalPoint(p.x, p.y, x, y); }); }
Vec2 Body::getLocalVector(Vec2 v) const { return getVec2([&](float &x, float &y) { body(*this)->getLocalVector(v.x, v.y, x, y); }); }

std::vector<Vec2> Body::getWorldPoints(const std::vector<Vec2> &local) const
{
	std::vector<Vec2> points;
	for (Vec2 point : local)
		points.push_back(getWorldPoint(point));
	return points;
}

std::vector<Vec2> Body::getLocalPoints(const std::vector<Vec2> &world) const
{
	std::vector<Vec2> points;
	for (Vec2 point : world)
		points.push_back(getLocalPoint(point));
	return points;
}

bool Body::isTouching(const Body &other) const { return body(*this)->isTouching(body(other)); }
Shape Body::getShape() const { return wrap<Shape>(body(*this)->getShape()); }
std::vector<Shape> Body::getShapes() const { return wrapAll<Shape>(body(*this)->getShapes()); }
std::vector<Joint> Body::getJoints() const { return wrapAll<Joint>(body(*this)->getJoints()); }
std::vector<Contact> Body::getContacts() const { return wrapAll<Contact>(body(*this)->getContacts()); }
// Setting user data swaps it, so that the old value is destroyed at the end.
void Body::setUserData(std::any data) { body(*this)->setUserData(data); }
const std::any &Body::getUserData() const { return body(*this)->getUserData(); }

// Shape.

ShapeType Shape::getType() const { return convert<ShapeType>(shape(*this)->getType()); }

void Shape::destroy()
{
	shape(*this)->throwIfFixtureNotValid();
	shape(*this)->destroy();
}

bool Shape::isDestroyed() const { return !shape(*this)->isValid(); }
Body Shape::getBody() const { return wrap<Body>(shape(*this)->getBody()); }
void Shape::setFriction(float friction) { shape(*this)->setFriction(friction); }
float Shape::getFriction() const { return shape(*this)->getFriction(); }
void Shape::setRestitution(float restitution) { shape(*this)->setRestitution(restitution); }
float Shape::getRestitution() const { return shape(*this)->getRestitution(); }
void Shape::setDensity(float density) { shape(*this)->setDensity(density); }
float Shape::getDensity() const { return shape(*this)->getDensity(); }
void Shape::setSensor(bool sensor) { shape(*this)->setSensor(sensor); }
bool Shape::isSensor() const { return shape(*this)->isSensor(); }
void Shape::setCategory(uint16_t categories) { shape(*this)->setCategory(categories); }
uint16_t Shape::getCategory() const { return shape(*this)->getCategory(); }
void Shape::setMask(uint16_t categories) { shape(*this)->setMask(categories); }
uint16_t Shape::getMask() const { return shape(*this)->getMask(); }
void Shape::setGroupIndex(int group) { shape(*this)->setGroupIndex(group); }
int Shape::getGroupIndex() const { return shape(*this)->getGroupIndex(); }

void Shape::setFilterData(const FilterData &data)
{
	int values[3] = {data.categories, data.collidesWith, data.group};
	shape(*this)->setFilterData(values);
}

FilterData Shape::getFilterData() const
{
	int values[3];
	shape(*this)->getFilterData(values);
	return {(uint16_t) values[0], (uint16_t) values[1], values[2]};
}

float Shape::getRadius() const { return shape(*this)->getRadius(); }
int Shape::getChildCount() const { return shape(*this)->getChildCount(); }
bool Shape::testPoint(Vec2 point) const { return shape(*this)->testPoint(point.x, point.y); }

std::optional<RayCastOutput> Shape::rayCast(Vec2 from, Vec2 to, float maxFraction, int child) const
{
	b2RayCastOutput output;
	if (!shape(*this)->rayCast(output, toB2(from), toB2(to), maxFraction, child))
		return {};
	return RayCastOutput{toVec2(output.normal), output.fraction};
}

BoundingBox Shape::getBoundingBox(int child) const { return toBox(shape(*this)->getBoundingBox(child)); }
MassData Shape::getMassData() const { return toMassData(shape(*this)->getMassData()); }

bool Shape::testPoint(const Transform &t, Vec2 point) const
{
	return shape(*this)->testPoint(t.position.x, t.position.y, t.angle, point.x, point.y);
}

std::optional<RayCastOutput> Shape::rayCast(const Transform &t, Vec2 from, Vec2 to, float maxFraction, int child) const
{
	b2RayCastOutput output;
	if (!shape(*this)->rayCast(output, toB2(from), toB2(to), maxFraction, t.position.x, t.position.y, t.angle, child))
		return {};
	return RayCastOutput{toVec2(output.normal), output.fraction};
}

BoundingBox Shape::computeAABB(const Transform &t, int child) const
{
	return toBox(shape(*this)->computeAABB(t.position.x, t.position.y, t.angle, child));
}

MassData Shape::computeMass(float density) const { return toMassData(shape(*this)->computeMass(density)); }
void Shape::setUserData(std::any data) { shape(*this)->setUserData(data); }
const std::any &Shape::getUserData() const { return shape(*this)->getUserData(); }

static lp::CircleShape *circle(const CircleShape &handle)
{
	shape(handle)->throwIfShapeNotValid();
	return shape<lp::CircleShape>(handle);
}

void CircleShape::setRadius(float radius) { circle(*this)->setRadius(radius); }
void CircleShape::setPoint(float x, float y) { circle(*this)->setPoint(x, y); }
Vec2 CircleShape::getPoint() const { return getVec2([&](float &x, float &y) { circle(*this)->getPoint(x, y); }); }

std::vector<Vec2> PolygonShape::getPoints() const { return toVec2s(shape<lp::PolygonShape>(*this)->getPoints()); }
bool PolygonShape::validate() const { return shape<lp::PolygonShape>(*this)->validate(); }

std::vector<Vec2> EdgeShape::getPoints() const { return toVec2s(shape<lp::EdgeShape>(*this)->getPoints()); }
void EdgeShape::setPreviousVertex(float x, float y) { shape<lp::EdgeShape>(*this)->setPreviousVertex(x, y); }
Vec2 EdgeShape::getPreviousVertex() const { return toVec2(shape<lp::EdgeShape>(*this)->getPreviousVertex()); }
void EdgeShape::setNextVertex(float x, float y) { shape<lp::EdgeShape>(*this)->setNextVertex(x, y); }
Vec2 EdgeShape::getNextVertex() const { return toVec2(shape<lp::EdgeShape>(*this)->getNextVertex()); }

int ChainShape::getVertexCount() const { return shape<lp::ChainShape>(*this)->getVertexCount(); }
Vec2 ChainShape::getPoint(int index) const { return toVec2(shape<lp::ChainShape>(*this)->getPoint(index)); }

std::vector<Vec2> ChainShape::getPoints() const
{
	std::vector<Vec2> points;
	for (int i = 0; i < getVertexCount(); i++)
		points.push_back(getPoint(i));
	return points;
}

EdgeShape ChainShape::getChildEdge(int index) const
{
	shape(*this)->throwIfChildNotValid(index);
	return adopt<EdgeShape>(shape<lp::ChainShape>(*this)->getChildEdge(index));
}

void ChainShape::setPreviousVertex(float x, float y) { shape<lp::ChainShape>(*this)->setPreviousVertex(x, y); }
Vec2 ChainShape::getPreviousVertex() const { return toVec2(shape<lp::ChainShape>(*this)->getPreviousVertex()); }
void ChainShape::setNextVertex(float x, float y) { shape<lp::ChainShape>(*this)->setNextVertex(x, y); }
Vec2 ChainShape::getNextVertex() const { return toVec2(shape<lp::ChainShape>(*this)->getNextVertex()); }

// Joints.

JointType Joint::getType() const { return convert<JointType>(joint(*this)->getType()); }
void Joint::destroy() { joint(*this)->destroyJoint(); }
bool Joint::isDestroyed() const { return !get<lp::Joint>(*this)->isValid(); }
Body Joint::getBodyA() const { return wrap<Body>(joint(*this)->getBodyA()); }
Body Joint::getBodyB() const { return wrap<Body>(joint(*this)->getBodyB()); }
Vec2 Joint::getAnchorA() const { return toVec2(joint(*this)->getAnchorA()); }
Vec2 Joint::getAnchorB() const { return toVec2(joint(*this)->getAnchorB()); }
Vec2 Joint::getReactionForce(float inverseDt) const { return toVec2(joint(*this)->getReactionForce(inverseDt)); }
float Joint::getReactionTorque(float inverseDt) const { return joint(*this)->getReactionTorque(inverseDt); }
bool Joint::getCollideConnected() const { return joint(*this)->getCollideConnected(); }
void Joint::setUserData(std::any data) { joint(*this)->setUserData(data); }
const std::any &Joint::getUserData() const { return joint(*this)->getUserData(); }

// Defines a method that forwards to the method of LOVE's joint with the same
// name.
#define JOINT_GET(JOINT, TYPE, NAME) \
	TYPE JOINT::NAME() const { return joint<lp::JOINT>(*this)->NAME(); }
#define JOINT_GET_VEC2(JOINT, NAME) \
	Vec2 JOINT::NAME() const { return toVec2(joint<lp::JOINT>(*this)->NAME()); }
#define JOINT_SET(JOINT, NAME, TYPE) \
	void JOINT::NAME(TYPE value) { joint<lp::JOINT>(*this)->NAME(value); }

JOINT_SET(DistanceJoint, setLength, float)
JOINT_GET(DistanceJoint, float, getLength)
JOINT_SET(DistanceJoint, setStiffness, float)
JOINT_GET(DistanceJoint, float, getStiffness)
JOINT_SET(DistanceJoint, setDamping, float)
JOINT_GET(DistanceJoint, float, getDamping)

JOINT_GET(RevoluteJoint, float, getJointAngle)
JOINT_GET(RevoluteJoint, float, getJointSpeed)
JOINT_SET(RevoluteJoint, setMotorEnabled, bool)
JOINT_GET(RevoluteJoint, bool, isMotorEnabled)
JOINT_SET(RevoluteJoint, setMaxMotorTorque, float)
JOINT_GET(RevoluteJoint, float, getMaxMotorTorque)
JOINT_SET(RevoluteJoint, setMotorSpeed, float)
JOINT_GET(RevoluteJoint, float, getMotorSpeed)
JOINT_SET(RevoluteJoint, setLimitsEnabled, bool)
JOINT_GET(RevoluteJoint, bool, areLimitsEnabled)
JOINT_SET(RevoluteJoint, setLowerLimit, float)
JOINT_SET(RevoluteJoint, setUpperLimit, float)
JOINT_GET(RevoluteJoint, float, getLowerLimit)
JOINT_GET(RevoluteJoint, float, getUpperLimit)
JOINT_GET(RevoluteJoint, float, getReferenceAngle)
float RevoluteJoint::getMotorTorque(float inverseDt) const { return joint<lp::RevoluteJoint>(*this)->getMotorTorque(inverseDt); }
void RevoluteJoint::setLimits(float lower, float upper) { joint<lp::RevoluteJoint>(*this)->setLimits(lower, upper); }

JOINT_GET(PrismaticJoint, float, getJointTranslation)
JOINT_GET(PrismaticJoint, float, getJointSpeed)
JOINT_SET(PrismaticJoint, setMotorEnabled, bool)
JOINT_GET(PrismaticJoint, bool, isMotorEnabled)
JOINT_SET(PrismaticJoint, setMaxMotorForce, float)
JOINT_GET(PrismaticJoint, float, getMaxMotorForce)
JOINT_SET(PrismaticJoint, setMotorSpeed, float)
JOINT_GET(PrismaticJoint, float, getMotorSpeed)
JOINT_SET(PrismaticJoint, setLimitsEnabled, bool)
JOINT_GET(PrismaticJoint, bool, areLimitsEnabled)
JOINT_SET(PrismaticJoint, setLowerLimit, float)
JOINT_SET(PrismaticJoint, setUpperLimit, float)
JOINT_GET(PrismaticJoint, float, getLowerLimit)
JOINT_GET(PrismaticJoint, float, getUpperLimit)
JOINT_GET_VEC2(PrismaticJoint, getAxis)
JOINT_GET(PrismaticJoint, float, getReferenceAngle)
float PrismaticJoint::getMotorForce(float inverseDt) const { return joint<lp::PrismaticJoint>(*this)->getMotorForce(inverseDt); }
void PrismaticJoint::setLimits(float lower, float upper) { joint<lp::PrismaticJoint>(*this)->setLimits(lower, upper); }

void MouseJoint::setTarget(float x, float y) { joint<lp::MouseJoint>(*this)->setTarget(x, y); }
JOINT_GET_VEC2(MouseJoint, getTarget)
JOINT_SET(MouseJoint, setMaxForce, float)
JOINT_GET(MouseJoint, float, getMaxForce)
JOINT_SET(MouseJoint, setStiffness, float)
JOINT_GET(MouseJoint, float, getStiffness)
JOINT_SET(MouseJoint, setDamping, float)
JOINT_GET(MouseJoint, float, getDamping)

JOINT_GET_VEC2(PulleyJoint, getGroundAnchorA)
JOINT_GET_VEC2(PulleyJoint, getGroundAnchorB)
JOINT_GET(PulleyJoint, float, getLengthA)
JOINT_GET(PulleyJoint, float, getLengthB)
JOINT_GET(PulleyJoint, float, getRatio)

JOINT_SET(GearJoint, setRatio, float)
JOINT_GET(GearJoint, float, getRatio)
Joint GearJoint::getJointA() const { return wrap<Joint>(joint<lp::GearJoint>(*this)->getJointA()); }
Joint GearJoint::getJointB() const { return wrap<Joint>(joint<lp::GearJoint>(*this)->getJointB()); }

JOINT_SET(FrictionJoint, setMaxForce, float)
JOINT_GET(FrictionJoint, float, getMaxForce)
JOINT_SET(FrictionJoint, setMaxTorque, float)
JOINT_GET(FrictionJoint, float, getMaxTorque)

JOINT_SET(WeldJoint, setStiffness, float)
JOINT_GET(WeldJoint, float, getStiffness)
JOINT_SET(WeldJoint, setDamping, float)
JOINT_GET(WeldJoint, float, getDamping)
JOINT_GET(WeldJoint, float, getReferenceAngle)

JOINT_GET(WheelJoint, float, getJointTranslation)
JOINT_GET(WheelJoint, float, getJointSpeed)
JOINT_SET(WheelJoint, setMotorEnabled, bool)
JOINT_GET(WheelJoint, bool, isMotorEnabled)
JOINT_SET(WheelJoint, setMotorSpeed, float)
JOINT_GET(WheelJoint, float, getMotorSpeed)
JOINT_SET(WheelJoint, setMaxMotorTorque, float)
JOINT_GET(WheelJoint, float, getMaxMotorTorque)
JOINT_SET(WheelJoint, setStiffness, float)
JOINT_GET(WheelJoint, float, getStiffness)
JOINT_SET(WheelJoint, setDamping, float)
JOINT_GET(WheelJoint, float, getDamping)
JOINT_GET_VEC2(WheelJoint, getAxis)
float WheelJoint::getMotorTorque(float inverseDt) const { return joint<lp::WheelJoint>(*this)->getMotorTorque(inverseDt); }

JOINT_SET(RopeJoint, setMaxLength, float)
JOINT_GET(RopeJoint, float, getMaxLength)

void MotorJoint::setLinearOffset(float x, float y) { joint<lp::MotorJoint>(*this)->setLinearOffset(x, y); }
JOINT_GET_VEC2(MotorJoint, getLinearOffset)
JOINT_SET(MotorJoint, setAngularOffset, float)
JOINT_GET(MotorJoint, float, getAngularOffset)
JOINT_SET(MotorJoint, setMaxForce, float)
JOINT_GET(MotorJoint, float, getMaxForce)
JOINT_SET(MotorJoint, setMaxTorque, float)
JOINT_GET(MotorJoint, float, getMaxTorque)
JOINT_SET(MotorJoint, setCorrectionFactor, float)
JOINT_GET(MotorJoint, float, getCorrectionFactor)

// Contact.

bool Contact::isValid() const { return get<lp::Contact>(*this)->isValid(); }
std::vector<Vec2> Contact::getPositions() const { return toVec2s(contact(*this)->getPositions()); }
Vec2 Contact::getNormal() const { return toVec2(contact(*this)->getNormal()); }

std::pair<Shape, Shape> Contact::getShapes() const
{
	lp::Shape *a = nullptr, *b = nullptr;
	contact(*this)->getShapes(a, b);
	return {wrap<Shape>(a), wrap<Shape>(b)};
}

std::pair<int, int> Contact::getChildren() const
{
	int a = 0, b = 0;
	contact(*this)->getChildren(a, b);
	return {a, b};
}

bool Contact::isTouching() const { return contact(*this)->isTouching(); }
void Contact::setEnabled(bool enable) { contact(*this)->setEnabled(enable); }
bool Contact::isEnabled() const { return contact(*this)->isEnabled(); }
void Contact::setFriction(float friction) { contact(*this)->setFriction(friction); }
float Contact::getFriction() const { return contact(*this)->getFriction(); }
void Contact::resetFriction() { contact(*this)->resetFriction(); }
void Contact::setRestitution(float restitution) { contact(*this)->setRestitution(restitution); }
float Contact::getRestitution() const { return contact(*this)->getRestitution(); }
void Contact::resetRestitution() { contact(*this)->resetRestitution(); }
void Contact::setTangentSpeed(float speed) { contact(*this)->setTangentSpeed(speed); }
float Contact::getTangentSpeed() const { return contact(*this)->getTangentSpeed(); }

// World.

void World::update(double dt, int velocityIterations, int positionIterations)
{
	world(*this)->update((float) dt, velocityIterations, positionIterations);
}

void World::destroy() { world(*this)->destroy(); }
bool World::isDestroyed() const { return !get<lp::World>(*this)->isValid(); }
bool World::isLocked() const { return world(*this)->isLocked(); }

static lp::World::ContactFunction toLove(const ContactCallback &callback)
{
	if (!callback)
		return nullptr;
	return [callback](lp::Shape *a, lp::Shape *b, lp::Contact *c)
	{
		Contact contact = wrap<Contact>(c);
		callback(wrap<Shape>(a), wrap<Shape>(b), contact);
	};
}

void World::setCallbacks(const WorldCallbacks &callbacks)
{
	lp::World::Callbacks c;
	c.begin = toLove(callbacks.beginContact);
	c.end = toLove(callbacks.endContact);
	c.preSolve = toLove(callbacks.preSolve);
	if (callbacks.postSolve)
	{
		c.postSolve = [postSolve = callbacks.postSolve](lp::Shape *a, lp::Shape *b, lp::Contact *c, const b2ContactImpulse &impulse)
		{
			std::vector<ContactImpulse> impulses;
			for (int i = 0; i < impulse.count; i++)
				impulses.push_back({lp::Physics::scaleUp(impulse.normalImpulses[i]), lp::Physics::scaleUp(impulse.tangentImpulses[i])});
			Contact contact = wrap<Contact>(c);
			postSolve(wrap<Shape>(a), wrap<Shape>(b), contact, impulses);
		};
	}
	world(*this)->setCallbacks(c);
}

void World::setContactFilter(const std::function<bool(const Shape &, const Shape &)> &filter)
{
	if (filter)
		world(*this)->setContactFilter([filter](lp::Shape *a, lp::Shape *b) { return filter(wrap<Shape>(a), wrap<Shape>(b)); });
	else
		world(*this)->setContactFilter(nullptr);
}

void World::setGravity(float x, float y) { world(*this)->setGravity(x, y); }
Vec2 World::getGravity() const { return toVec2(world(*this)->getGravity()); }
void World::translateOrigin(float x, float y) { world(*this)->translateOrigin(x, y); }
void World::setSleepingAllowed(bool allow) { world(*this)->setSleepingAllowed(allow); }
bool World::isSleepingAllowed() const { return world(*this)->isSleepingAllowed(); }
int World::getBodyCount() const { return world(*this)->getBodyCount(); }
int World::getJointCount() const { return world(*this)->getJointCount(); }
int World::getContactCount() const { return world(*this)->getContactCount(); }
std::vector<Body> World::getBodies() const { return wrapAll<Body>(world(*this)->getBodies()); }
std::vector<Joint> World::getJoints() const { return wrapAll<Joint>(world(*this)->getJoints()); }
std::vector<Contact> World::getContacts() const { return wrapAll<Contact>(world(*this)->getContacts()); }

void World::queryShapesInArea(const BoundingBox &area, const std::function<bool(const Shape &)> &callback) const
{
	world(*this)->queryShapesInArea(toB2(area), [&](lp::Shape *shape) { return callback(wrap<Shape>(shape)); });
}

std::vector<Shape> World::getShapesInArea(const BoundingBox &area, uint16_t categories) const
{
	return wrapAll<Shape>(world(*this)->getShapesInArea(toB2(area), categories));
}

static RayCastHit toHit(const lp::World::RayCastHit &hit)
{
	return {wrap<Shape>(hit.shape), toVec2(hit.point), toVec2(hit.normal), hit.fraction};
}

void World::rayCast(Vec2 from, Vec2 to, const std::function<float(const RayCastHit &)> &callback) const
{
	world(*this)->rayCast(toB2(from), toB2(to), [&](const lp::World::RayCastHit &hit) { return callback(toHit(hit)); });
}

static std::optional<RayCastHit> rayCastOne(const World &handle, Vec2 from, Vec2 to, uint16_t categories, bool any)
{
	lp::World::RayCastHit hit;
	if (!world(handle)->rayCastOne(toB2(from), toB2(to), categories, any, hit))
		return {};
	return toHit(hit);
}

std::optional<RayCastHit> World::rayCastAny(Vec2 from, Vec2 to, uint16_t categories) const
{
	return rayCastOne(*this, from, to, categories, true);
}

std::optional<RayCastHit> World::rayCastClosest(Vec2 from, Vec2 to, uint16_t categories) const
{
	return rayCastOne(*this, from, to, categories, false);
}

// Module functions.

void setMeter(float scale) { lp::Physics::setMeter(scale); }
float getMeter() { return lp::Physics::getMeter(); }

World newWorld(float gravityX, float gravityY, bool allowSleep)
{
	return adopt<World>(instance()->newWorld(gravityX, gravityY, allowSleep));
}

static void checkUnlocked(const World &handle)
{
	if (world(handle)->isLocked())
		throw love::Exception("Objects cannot be created while the world is updating.");
}

static void checkUnlocked(const Body &handle)
{
	checkUnlocked(handle.getWorld());
}

static void checkJoint(const Body &a, const Body &b)
{
	checkUnlocked(a);
	if (a.getWorld() != b.getWorld())
		throw love::Exception("Bodies of different worlds cannot be connected.");
}

Body newBody(const World &w, float x, float y, BodyType type)
{
	checkUnlocked(w);
	return adopt<Body>(instance()->newBody(world(w), x, y, convert<lp::Body::Type>(type)));
}

// Creates a body and drops the reference to the shape that comes with it.
template <typename S, typename Create>
static Body newBodyWithShape(const World &w, Create create)
{
	checkUnlocked(w);
	S *shape = nullptr;
	Body body = adopt<Body>(create(world(w), shape));
	shape->release();
	return body;
}

Body newCircleBody(const World &w, BodyType type, float x, float y, float radius)
{
	return newBodyWithShape<lp::CircleShape>(w, [&](lp::World *world, lp::CircleShape *&shape)
	{
		return instance()->newCircleBody(world, convert<lp::Body::Type>(type), x, y, radius, shape);
	});
}

Body newRectangleBody(const World &w, BodyType type, float x, float y, float width, float height, float angle)
{
	return newBodyWithShape<lp::PolygonShape>(w, [&](lp::World *world, lp::PolygonShape *&shape)
	{
		return instance()->newRectangleBody(world, convert<lp::Body::Type>(type), x, y, width, height, angle, shape);
	});
}

Body newPolygonBody(const World &w, BodyType type, const std::vector<Vec2> &points)
{
	return newBodyWithShape<lp::PolygonShape>(w, [&](lp::World *world, lp::PolygonShape *&shape)
	{
		return instance()->newPolygonBody(world, convert<lp::Body::Type>(type), fervor::toLove(points).data(), (int) points.size(), shape);
	});
}

Body newEdgeBody(const World &w, BodyType type, Vec2 a, Vec2 b)
{
	return newBodyWithShape<lp::EdgeShape>(w, [&](lp::World *world, lp::EdgeShape *&shape)
	{
		return instance()->newEdgeBody(world, convert<lp::Body::Type>(type), a.x, a.y, b.x, b.y, shape);
	});
}

Body newEdgeBody(const World &w, BodyType type, Vec2 a, Vec2 b, Vec2 previous, Vec2 next)
{
	return newBodyWithShape<lp::EdgeShape>(w, [&](lp::World *world, lp::EdgeShape *&shape)
	{
		return instance()->newEdgeBody(world, convert<lp::Body::Type>(type), a.x, a.y, b.x, b.y, previous.x, previous.y, next.x, next.y, shape);
	});
}

static void checkChain(bool loop, const std::vector<Vec2> &points)
{
	size_t min = loop ? 3 : 2;
	if (points.size() < min)
		throw love::Exception("Expected a minimum of %zu vertices, got %zu.", min, points.size());
}

Body newChainBody(const World &w, BodyType type, bool loop, const std::vector<Vec2> &points)
{
	checkChain(loop, points);
	return newBodyWithShape<lp::ChainShape>(w, [&](lp::World *world, lp::ChainShape *&shape)
	{
		return instance()->newChainBody(world, convert<lp::Body::Type>(type), loop, fervor::toLove(points).data(), (int) points.size(), shape);
	});
}

CircleShape newCircleShape(const Body &b, float radius)
{
	return newCircleShape(b, 0, 0, radius);
}

CircleShape newCircleShape(const Body &b, float x, float y, float radius)
{
	checkUnlocked(b);
	return adopt<CircleShape>(instance()->newCircleShape(body(b), x, y, radius));
}

PolygonShape newRectangleShape(const Body &b, float width, float height)
{
	return newRectangleShape(b, 0, 0, width, height, 0);
}

PolygonShape newRectangleShape(const Body &b, float x, float y, float width, float height, float angle)
{
	checkUnlocked(b);
	return adopt<PolygonShape>(instance()->newRectangleShape(body(b), x, y, width, height, angle));
}

PolygonShape newPolygonShape(const Body &b, const std::vector<Vec2> &points)
{
	checkUnlocked(b);
	return adopt<PolygonShape>(instance()->newPolygonShape(body(b), fervor::toLove(points).data(), (int) points.size()));
}

EdgeShape newEdgeShape(const Body &b, Vec2 p1, Vec2 p2)
{
	checkUnlocked(b);
	return adopt<EdgeShape>(instance()->newEdgeShape(body(b), p1.x, p1.y, p2.x, p2.y));
}

EdgeShape newEdgeShape(const Body &b, Vec2 p1, Vec2 p2, Vec2 previous, Vec2 next)
{
	checkUnlocked(b);
	return adopt<EdgeShape>(instance()->newEdgeShape(body(b), p1.x, p1.y, p2.x, p2.y, previous.x, previous.y, next.x, next.y));
}

ChainShape newChainShape(const Body &b, bool loop, const std::vector<Vec2> &points)
{
	checkUnlocked(b);
	checkChain(loop, points);
	return adopt<ChainShape>(instance()->newChainShape(body(b), loop, fervor::toLove(points).data(), (int) points.size()));
}

DistanceJoint newDistanceJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected)
{
	checkJoint(a, b);
	return adopt<DistanceJoint>(instance()->newDistanceJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, collideConnected));
}

MouseJoint newMouseJoint(const Body &b, float x, float y)
{
	checkUnlocked(b);
	return adopt<MouseJoint>(instance()->newMouseJoint(body(b), x, y));
}

RevoluteJoint newRevoluteJoint(const Body &a, const Body &b, Vec2 anchor, bool collideConnected)
{
	return newRevoluteJoint(a, b, anchor, anchor, collideConnected);
}

RevoluteJoint newRevoluteJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected, std::optional<float> referenceAngle)
{
	checkJoint(a, b);
	if (referenceAngle)
		return adopt<RevoluteJoint>(instance()->newRevoluteJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, collideConnected, *referenceAngle));
	return adopt<RevoluteJoint>(instance()->newRevoluteJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, collideConnected));
}

PrismaticJoint newPrismaticJoint(const Body &a, const Body &b, Vec2 anchor, Vec2 axis, bool collideConnected)
{
	return newPrismaticJoint(a, b, anchor, anchor, axis, collideConnected);
}

PrismaticJoint newPrismaticJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, Vec2 axis, bool collideConnected, std::optional<float> referenceAngle)
{
	checkJoint(a, b);
	if (referenceAngle)
		return adopt<PrismaticJoint>(instance()->newPrismaticJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, axis.x, axis.y, collideConnected, *referenceAngle));
	return adopt<PrismaticJoint>(instance()->newPrismaticJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, axis.x, axis.y, collideConnected));
}

PulleyJoint newPulleyJoint(const Body &a, const Body &b, Vec2 groundAnchorA, Vec2 groundAnchorB, Vec2 anchorA, Vec2 anchorB, float ratio, bool collideConnected)
{
	checkJoint(a, b);
	return adopt<PulleyJoint>(instance()->newPulleyJoint(body(a), body(b), toB2(groundAnchorA), toB2(groundAnchorB), toB2(anchorA), toB2(anchorB), ratio, collideConnected));
}

GearJoint newGearJoint(const Joint &a, const Joint &b, float ratio, bool collideConnected)
{
	checkJoint(a.getBodyA(), b.getBodyA());
	return adopt<GearJoint>(instance()->newGearJoint(joint(a), joint(b), ratio, collideConnected));
}

FrictionJoint newFrictionJoint(const Body &a, const Body &b, Vec2 anchor, bool collideConnected)
{
	return newFrictionJoint(a, b, anchor, anchor, collideConnected);
}

FrictionJoint newFrictionJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected)
{
	checkJoint(a, b);
	return adopt<FrictionJoint>(instance()->newFrictionJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, collideConnected));
}

WeldJoint newWeldJoint(const Body &a, const Body &b, Vec2 anchor, bool collideConnected)
{
	return newWeldJoint(a, b, anchor, anchor, collideConnected);
}

WeldJoint newWeldJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, bool collideConnected, std::optional<float> referenceAngle)
{
	checkJoint(a, b);
	if (referenceAngle)
		return adopt<WeldJoint>(instance()->newWeldJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, collideConnected, *referenceAngle));
	return adopt<WeldJoint>(instance()->newWeldJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, collideConnected));
}

WheelJoint newWheelJoint(const Body &a, const Body &b, Vec2 anchor, Vec2 axis, bool collideConnected)
{
	return newWheelJoint(a, b, anchor, anchor, axis, collideConnected);
}

WheelJoint newWheelJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, Vec2 axis, bool collideConnected)
{
	checkJoint(a, b);
	return adopt<WheelJoint>(instance()->newWheelJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, axis.x, axis.y, collideConnected));
}

RopeJoint newRopeJoint(const Body &a, const Body &b, Vec2 anchorA, Vec2 anchorB, float maxLength, bool collideConnected)
{
	checkJoint(a, b);
	return adopt<RopeJoint>(instance()->newRopeJoint(body(a), body(b), anchorA.x, anchorA.y, anchorB.x, anchorB.y, maxLength, collideConnected));
}

MotorJoint newMotorJoint(const Body &a, const Body &b, float correctionFactor, bool collideConnected)
{
	checkJoint(a, b);
	return adopt<MotorJoint>(instance()->newMotorJoint(body(a), body(b), correctionFactor, collideConnected));
}

Distance getDistance(const Shape &a, const Shape &b)
{
	b2Vec2 pointA, pointB;
	float distance = instance()->getDistance(shape(a), shape(b), pointA, pointB);
	return {distance, toVec2(pointA), toVec2(pointB)};
}

static b2Body *bodyOrGround(const Body &a, const Body &b)
{
	return b ? body(b)->body : body(a)->getWorld()->getGroundBody();
}

Spring computeLinearStiffness(const Oscillation &o, const Body &a, const Body &b)
{
	Spring spring;
	lp::Physics::computeLinearStiffness(spring.stiffness, spring.damping, o.frequency, o.dampingRatio, body(a)->body, bodyOrGround(a, b));
	return spring;
}

Oscillation computeLinearFrequency(const Spring &spring, const Body &a, const Body &b)
{
	Oscillation o;
	lp::Physics::computeLinearFrequency(o.frequency, o.dampingRatio, spring.stiffness, spring.damping, body(a)->body, bodyOrGround(a, b));
	return o;
}

Spring computeAngularStiffness(const Oscillation &o, const Body &a, const Body &b)
{
	Spring spring;
	lp::Physics::computeAngularStiffness(spring.stiffness, spring.damping, o.frequency, o.dampingRatio, body(a)->body, bodyOrGround(a, b));
	return spring;
}

Oscillation computeAngularFrequency(const Spring &spring, const Body &a, const Body &b)
{
	Oscillation o;
	lp::Physics::computeAngularFrequency(o.frequency, o.dampingRatio, spring.stiffness, spring.damping, body(a)->body, bodyOrGround(a, b));
	return o;
}

}
}
