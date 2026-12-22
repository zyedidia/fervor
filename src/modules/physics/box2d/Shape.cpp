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

#include "Shape.h"

// Module
#include "Body.h"
#include "World.h"
#include "Physics.h"

namespace love
{
namespace physics
{
namespace box2d
{

Shape::Shape(Body *body, const b2Shape &shape)
	: shape(nullptr)
	, own(false)
	, shapeType(SHAPE_INVALID)
	, body(body)
	, fixture(nullptr)
{
	if (body)
	{
		b2FixtureDef def;
		def.shape = &shape;
		def.userData.pointer = (uintptr_t)this;

		// 0 density stops CreateFixture from calling b2Body::ResetMassData().
		def.density = body->hasCustomMassData() ? 0.0f : 1.0f;

		try
		{
			fixture = body->body->CreateFixture(&def);
			this->shape = fixture->GetShape();

			if (body->hasCustomMassData())
				setDensity(1.0f);
		}
		catch (...)
		{
			// Box2D can fail after it adds the fixture to the body.
			b2Fixture *f = body->body->GetFixtureList();
			if (f && f->GetUserData().pointer == (uintptr_t)this)
				body->body->DestroyFixture(f);
			throw;
		}

		retain(); // Shape::destroy does the release().
	}
	else
	{
		// Path to support deprecated APIs.
		auto physics = Module::getInstance<Physics>(Module::M_PHYSICS);
		this->shape = shape.Clone(physics->getBlockAllocator());
		own = true;
	}

	switch (this->shape->GetType())
	{
	case b2Shape::e_circle:
		shapeType = SHAPE_CIRCLE;
		break;
	case b2Shape::e_polygon:
		shapeType = SHAPE_POLYGON;
		break;
	case b2Shape::e_edge:
		shapeType = SHAPE_EDGE;
		break;
	case b2Shape::e_chain:
		shapeType = SHAPE_CHAIN;
		break;
	default:
		shapeType = SHAPE_INVALID;
		break;
	}
}

Shape::~Shape()
{
	if (shape && own)
	{
		auto physics = Module::getInstance<Physics>(Module::M_PHYSICS);
		auto allocator = physics->getBlockAllocator();

		// Taken from b2Fixture::Destroy. Not very pretty...
		switch (shapeType)
		{
		case SHAPE_CIRCLE:
		{
			b2CircleShape *s = (b2CircleShape*)shape;
			s->~b2CircleShape();
			allocator->Free(s, sizeof(b2CircleShape));
			break;
		}
		case SHAPE_EDGE:
		{
			b2EdgeShape *s = (b2EdgeShape*)shape;
			s->~b2EdgeShape();
			allocator->Free(s, sizeof(b2EdgeShape));
			break;
		}
		case SHAPE_POLYGON:
		{
			b2PolygonShape *s = (b2PolygonShape*)shape;
			s->~b2PolygonShape();
			allocator->Free(s, sizeof(b2PolygonShape));
			break;
		}
		case SHAPE_CHAIN:
		{
			b2ChainShape *s = (b2ChainShape*)shape;
			s->~b2ChainShape();
			allocator->Free(s, sizeof(b2ChainShape));
			break;
		}
		default:
			break;
		}
	}

}

void Shape::destroy()
{
	if (fixture == nullptr)
		return;

	// Save reference for destruction at the end of the operation.
	World *world = body->world;
	this->retain();
	world->destructShapes.push_back(this);

	if (!world->isBusy())
		world->perform([]() {});
}

void Shape::destroyNow(bool implicit)
{
	if (fixture == nullptr)
		return;

	World *world = body->world;
	if (!implicit)
		body->body->DestroyFixture(fixture);

	fixture = nullptr;
	shape = nullptr;
	body = nullptr;

	world->discard(userData);

	// Box2D fixture destroyed. Release its reference to the love Shape.
	release();
}

void Shape::throwIfFixtureNotValid() const
{
	if (fixture == nullptr)
		throw love::Exception("Shape must be active in the physics World to use this method.");
}

void Shape::throwIfShapeNotValid() const
{
	if (shape == nullptr)
		throw love::Exception("Cannot call this method on a destroyed Shape.");
}

void Shape::throwIfChildNotValid(int childIndex) const
{
	throwIfShapeNotValid();
	if (childIndex < 0 || childIndex >= shape->GetChildCount())
		throw love::Exception("Invalid Shape child index: %d", childIndex);
}

Shape::Type Shape::getType() const
{
	return shapeType;
}

void Shape::setFriction(float friction)
{
	throwIfFixtureNotValid();
	fixture->SetFriction(friction);
}

void Shape::setRestitution(float restitution)
{
	throwIfFixtureNotValid();
	fixture->SetRestitution(restitution);
}

void Shape::setDensity(float density)
{
	throwIfFixtureNotValid();
	fixture->SetDensity(density);
	if (!body->hasCustomMassData())
		body->resetMassData();
}

void Shape::setSensor(bool sensor)
{
	throwIfFixtureNotValid();
	fixture->SetSensor(sensor);
}

float Shape::getFriction() const
{
	throwIfFixtureNotValid();
	return fixture->GetFriction();
}

float Shape::getRestitution() const
{
	throwIfFixtureNotValid();
	return fixture->GetRestitution();
}

float Shape::getDensity() const
{
	throwIfFixtureNotValid();
	return fixture->GetDensity();
}

bool Shape::isSensor() const
{
	throwIfFixtureNotValid();
	return fixture->IsSensor();
}

Body *Shape::getBody() const
{
	return body;
}

float Shape::getRadius() const
{
	throwIfShapeNotValid();
	return Physics::scaleUp(shape->m_radius);
}

int Shape::getChildCount() const
{
	throwIfShapeNotValid();
	return shape->GetChildCount();
}

void Shape::setFilterData(int *v)
{
	throwIfFixtureNotValid();
	b2Filter f;
	f.categoryBits = (uint16) v[0];
	f.maskBits = (uint16) v[1];
	f.groupIndex = (int16) v[2];
	fixture->SetFilterData(f);
}

void Shape::getFilterData(int *v)
{
	throwIfFixtureNotValid();
	b2Filter f = fixture->GetFilterData();
	v[0] = (int) f.categoryBits;
	v[1] = (int) f.maskBits;
	v[2] = (int) f.groupIndex;
}

void Shape::setCategory(uint16 bits)
{
	throwIfFixtureNotValid();
	b2Filter f = fixture->GetFilterData();
	f.categoryBits = bits;
	fixture->SetFilterData(f);
}

void Shape::setMask(uint16 bits)
{
	throwIfFixtureNotValid();
	b2Filter f = fixture->GetFilterData();
	f.maskBits = ~bits;
	fixture->SetFilterData(f);
}

void Shape::setGroupIndex(int index)
{
	throwIfFixtureNotValid();
	b2Filter f = fixture->GetFilterData();
	f.groupIndex = (uint16)index;
	fixture->SetFilterData(f);
}

int Shape::getGroupIndex() const
{
	throwIfFixtureNotValid();
	b2Filter f = fixture->GetFilterData();
	return f.groupIndex;
}

uint16 Shape::getCategory() const
{
	throwIfFixtureNotValid();
	return fixture->GetFilterData().categoryBits;
}

uint16 Shape::getMask() const
{
	throwIfFixtureNotValid();
	return ~(fixture->GetFilterData().maskBits);
}

bool Shape::testPoint(float x, float y) const
{
	throwIfFixtureNotValid();
	return fixture->TestPoint(Physics::scaleDown(b2Vec2(x, y)));
}

bool Shape::testPoint(float x, float y, float r, float px, float py) const
{
	throwIfShapeNotValid();
	b2Vec2 point(px, py);
	b2Transform transform(Physics::scaleDown(b2Vec2(x, y)), b2Rot(r));
	return shape->TestPoint(transform, Physics::scaleDown(point));
}

static b2RayCastInput getRayCastInput(b2Vec2 p1, b2Vec2 p2, float maxFraction)
{
	b2RayCastInput input;
	input.p1 = Physics::scaleDown(p1);
	input.p2 = Physics::scaleDown(p2);
	input.maxFraction = maxFraction;
	return input;
}

bool Shape::rayCast(b2RayCastOutput &output, b2Vec2 p1, b2Vec2 p2, float maxFraction, int childIndex) const
{
	throwIfFixtureNotValid();
	throwIfChildNotValid(childIndex);
	return fixture->RayCast(&output, getRayCastInput(p1, p2, maxFraction), childIndex);
}

bool Shape::rayCast(b2RayCastOutput &output, b2Vec2 p1, b2Vec2 p2, float maxFraction, float x, float y, float r, int childIndex) const
{
	throwIfChildNotValid(childIndex);
	b2Transform transform(Physics::scaleDown(b2Vec2(x, y)), b2Rot(r));
	return shape->RayCast(&output, getRayCastInput(p1, p2, maxFraction), transform, childIndex);
}

b2AABB Shape::computeAABB(float x, float y, float r, int childIndex) const
{
	throwIfChildNotValid(childIndex);
	b2Transform transform(Physics::scaleDown(b2Vec2(x, y)), b2Rot(r));
	b2AABB box;
	shape->ComputeAABB(&box, transform, childIndex);
	return Physics::scaleUp(box);
}

b2MassData Shape::computeMass(float density) const
{
	throwIfShapeNotValid();
	b2MassData data;
	shape->ComputeMass(&data, density);
	data.center = Physics::scaleUp(data.center);
	data.I = Physics::scaleUp(Physics::scaleUp(data.I));
	return data;
}

b2AABB Shape::getBoundingBox(int childIndex) const
{
	throwIfFixtureNotValid();
	throwIfChildNotValid(childIndex);
	return Physics::scaleUp(fixture->GetAABB(childIndex));
}

b2MassData Shape::getMassData() const
{
	throwIfFixtureNotValid();
	b2MassData data;
	fixture->GetMassData(&data);
	data.center = Physics::scaleUp(data.center);
	data.I = Physics::scaleUp(Physics::scaleUp(data.I));
	return data;
}

} // box2d
} // physics
} // love
