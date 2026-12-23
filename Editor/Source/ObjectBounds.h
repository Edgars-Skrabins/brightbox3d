#pragma once

#include "Math/Geometry.h"

namespace BrightBox3D::Level
{
    class LevelObject;
}

namespace BrightBox3D::Editor::ObjectBounds
{
    Math::Bounds Local(const Level::LevelObject& object);
    Math::Bounds World(const Level::LevelObject& object);
    Math::Bounds WorldTree(const Level::LevelObject& object);
}
