#pragma once

#include "Level/Categories.h"
#include "Reflection/EngineObject.h"

namespace DeimosForge::Level
{
    class Level;

    DeimosClass(.category = Categories::Gameplay)
    class LevelBehavior : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        static LevelBehavior* Get(const Level& level);
    };
}
