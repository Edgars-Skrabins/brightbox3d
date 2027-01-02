#pragma once

#include "Math/Matrix4.h"
#include "Math/Vector3.h"
#include "Physics/Rigidbody.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <cstdint>
#include <vector>

namespace DeimosForge::Level
{
    class LevelObject;
    class Transform;
}

namespace DeimosForge::Physics
{
    using ShapeList = std::vector<JPH::RefConst<JPH::Shape>>;

    const Rigidbody* EnabledRigidbody(const Level::LevelObject& object);
    const Level::LevelObject& FindBodyOwner(const Level::LevelObject& object);
    Math::Matrix4 OffsetFromBodyOwner(const Level::LevelObject& object, const Level::LevelObject& owner);
    Math::Vector3 SignedScale(const Level::Transform& transform);
    uint64_t BoxRevision(const Level::LevelObject& object);
    ShapeList CollectSolids(const Level::LevelObject& owner, MotionType motion);
    ShapeList CollectSensors(const Level::LevelObject& object);
}
