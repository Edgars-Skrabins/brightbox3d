#pragma once

#include "Math/Matrix4.h"
#include "Math/Vector3.h"
#include "Physics/Rigidbody.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <vector>

namespace DeimosForge::Physics
{
    class Collider;

    JPH::RefConst<JPH::Shape> CreateColliderShape(const Collider& collider, MotionType motion);
    JPH::RefConst<JPH::Shape> CreateFallbackShape();
    JPH::RefConst<JPH::Shape> CombineShapes(const std::vector<JPH::RefConst<JPH::Shape>>& shapes);
    JPH::RefConst<JPH::Shape> ApplyScale(const JPH::RefConst<JPH::Shape>& shape, const Math::Vector3& scale);
    JPH::RefConst<JPH::Shape> ApplyOffset(const JPH::RefConst<JPH::Shape>& shape, const Math::Matrix4& offset);

    float CombineFriction(const JPH::Body& first, const JPH::SubShapeID& firstShape, const JPH::Body& second, const JPH::SubShapeID& secondShape);
    float CombineRestitution(const JPH::Body& first, const JPH::SubShapeID& firstShape, const JPH::Body& second, const JPH::SubShapeID& secondShape);
}
