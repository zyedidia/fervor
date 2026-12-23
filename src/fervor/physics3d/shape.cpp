#include "objects.h"

#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

#include <algorithm>
#include <cmath>

namespace fervor
{
namespace physics3d
{

love::Type ShapeObject::type("Shape", &love::Object::type);

ShapeObject *getShape(const Shape &handle)
{
	return get<ShapeObject>(handle);
}

static Shape newShape(ShapeType type, const JPH::ShapeSettings &settings, int partCount = 1)
{
	JPH::ShapeSettings::ShapeResult result = settings.Create();
	if (result.HasError())
		throw love::Exception("Could not create the shape: %s", result.GetError().c_str());
	return adopt<Shape>(new ShapeObject(type, result.Get(), partCount));
}

static Shape newConvexShape(ShapeType type, JPH::ConvexShapeSettings &&settings, float density)
{
	checkPositive(density, "density");
	settings.SetEmbedded();
	settings.SetDensity(density);
	Shape shape = newShape(type, settings);
	// Convex hulls can be flat, and the mass can be too small or large for a number.
	float mass = shape.getMass();
	if (!(mass > 0 && std::isfinite(mass)))
		throw love::Exception("The shape needs a volume.");
	return shape;
}

// Jolt rounds the edges of shapes by this radius, which has to fit into them.
static float getConvexRadius(float smallestExtent)
{
	return std::min(JPH::cDefaultConvexRadius, smallestExtent / 4);
}

ShapeType Shape::getType() const { return getShape(*this)->shapeType; }

BoundingBox Shape::getBoundingBox() const
{
	const JPH::Shape *shape = getShape(*this)->shape;
	JPH::AABox box = shape->GetLocalBounds();
	box.Translate(shape->GetCenterOfMass());
	return {fromJolt(box.mMin), fromJolt(box.mMax)};
}

float Shape::getVolume() const { return getShape(*this)->shape->GetVolume(); }

float Shape::getMass() const
{
	const JPH::Shape *shape = getShape(*this)->shape;
	return shape->MustBeStatic() ? 0 : shape->GetMassProperties().mMass;
}

std::vector<Vec3> Shape::getTriangles() const
{
	constexpr int COUNT = 256;
	const JPH::Shape *shape = getShape(*this)->shape;
	// Only the shapes inside of compound shapes have triangles.
	JPH::AllHitCollisionCollector<JPH::TransformedShapeCollector> collector;
	shape->CollectTransformedShapes(JPH::AABox::sBiggest(), shape->GetCenterOfMass(), JPH::Quat::sIdentity(), JPH::Vec3::sOne(), {}, collector, {});
	std::vector<Vec3> result;
	JPH::Float3 vertices[COUNT * 3];
	for (const JPH::TransformedShape &part : collector.mHits)
	{
		JPH::Shape::GetTrianglesContext context;
		part.GetTrianglesStart(context, JPH::AABox::sBiggest(), JPH::RVec3::sZero());
		while (int count = part.GetTrianglesNext(context, COUNT, vertices))
		{
			for (int i = 0; i < count * 3; i++)
				result.push_back({vertices[i].x, vertices[i].y, vertices[i].z});
		}
	}
	return result;
}

Shape newSphereShape(float radius, float density)
{
	initializeJolt();
	checkPositive(radius, "radius");
	return newConvexShape(ShapeType::Sphere, JPH::SphereShapeSettings(radius), density);
}

Shape newBoxShape(Vec3 size, float density)
{
	initializeJolt();
	for (float s : {size.x, size.y, size.z})
		checkPositive(s, "size");
	float smallest = std::min({size.x, size.y, size.z}) / 2;
	return newConvexShape(ShapeType::Box, JPH::BoxShapeSettings(toJolt(size / 2), getConvexRadius(smallest)), density);
}

Shape newCapsuleShape(float radius, float height, float density)
{
	initializeJolt();
	checkPositive(radius, "radius");
	checkFinite(height, "height");
	if (height <= radius * 2)
		throw love::Exception("The height of a capsule has to be more than twice its radius.");
	return newConvexShape(ShapeType::Capsule, JPH::CapsuleShapeSettings(height / 2 - radius, radius), density);
}

Shape newCylinderShape(float radius, float height, float density)
{
	initializeJolt();
	checkPositive(radius, "radius");
	checkPositive(height, "height");
	return newConvexShape(ShapeType::Cylinder, JPH::CylinderShapeSettings(height / 2, radius, getConvexRadius(std::min(radius, height / 2))), density);
}

Shape newConvexHullShape(const std::vector<Vec3> &points, float density)
{
	initializeJolt();
	JPH::Array<JPH::Vec3> vertices;
	JPH::AABox box;
	for (Vec3 point : points)
	{
		checkFinite(point, "point");
		vertices.push_back(toJolt(point));
		box.Encapsulate(vertices.back());
	}
	if (points.size() < 4)
		throw love::Exception("A convex hull needs at least 4 points.");
	return newConvexShape(ShapeType::ConvexHull, JPH::ConvexHullShapeSettings(vertices, getConvexRadius(box.GetExtent().ReduceMin())), density);
}

Shape newCompoundShape(const std::vector<ShapePart> &parts)
{
	initializeJolt();
	if (parts.empty())
		throw love::Exception("A compound shape needs at least one part.");
	JPH::StaticCompoundShapeSettings settings;
	settings.SetEmbedded();
	for (const ShapePart &part : parts)
	{
		checkFinite(part.position, "position");
		settings.AddShape(toJolt(part.position), toJolt(part.rotation), getShape(part.shape)->shape);
	}
	return newShape(ShapeType::Compound, settings, (int) parts.size());
}

Shape newMeshShape(const std::vector<Vec3> &vertices, const std::vector<uint32_t> &indices)
{
	initializeJolt();
	if (indices.empty() || indices.size() % 3 != 0)
		throw love::Exception("A mesh needs three indices for each triangle.");
	JPH::VertexList points;
	for (Vec3 vertex : vertices)
	{
		checkFinite(vertex, "vertex");
		points.push_back({vertex.x, vertex.y, vertex.z});
	}
	JPH::IndexedTriangleList triangles;
	for (size_t i = 0; i < indices.size(); i += 3)
	{
		for (size_t j = i; j < i + 3; j++)
		{
			if (indices[j] >= vertices.size())
				throw love::Exception("Index %u is not a vertex of the mesh.", indices[j]);
		}
		triangles.push_back(JPH::IndexedTriangle(indices[i], indices[i + 1], indices[i + 2], 0));
	}
	// This removes triangles without an area.
	JPH::MeshShapeSettings settings(std::move(points), std::move(triangles));
	settings.SetEmbedded();
	return newShape(ShapeType::Mesh, settings);
}

Shape newHeightFieldShape(const std::vector<float> &heights, Vec3 scale)
{
	initializeJolt();
	for (float s : {scale.x, scale.y, scale.z})
		checkPositive(s, "scale");
	auto count = (uint32_t) std::lround(std::sqrt((double) heights.size()));
	if (count < 3 || (size_t) count * count != heights.size())
		throw love::Exception("A height field needs the same number of rows and columns, and at least 3 of them.");
	for (float height : heights)
		checkFinite(height, "height");
	JPH::HeightFieldShapeSettings settings(heights.data(), JPH::Vec3::sZero(), toJolt(scale), count);
	settings.SetEmbedded();
	settings.mBitsPerSample = JPH::HeightFieldShapeConstants::cMaxBitsPerSample;
	return newShape(ShapeType::HeightField, settings);
}

}
}
