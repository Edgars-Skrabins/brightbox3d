#pragma once

#include "Math/Geometry.h"

namespace DeimosForge::Level
{
    class LevelObject;
}

namespace DeimosForge::Editor::ObjectBounds
{
    Math::Bounds Local(const Level::LevelObject& object);
    Math::Bounds World(const Level::LevelObject& object);
    Math::Bounds WorldTree(const Level::LevelObject& object);
}
