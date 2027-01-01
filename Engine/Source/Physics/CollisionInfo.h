#pragma once

#include "Math/Vector3.h"

namespace DeimosForge::Level
{
    class LevelObject;
}

namespace DeimosForge::Physics
{
    struct CollisionInfo
    {
        Level::LevelObject* other = nullptr;
        Math::Vector3 point;
        Math::Vector3 normal;
        Math::Vector3 relativeVelocity;
        bool isTrigger = false;
    };
}
