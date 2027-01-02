#pragma once

#include "Level/Categories.h"
#include "Reflection/EngineObject.h"

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Framework
{
    DeimosClass(.category = Categories::Gameplay, .icon = Icon::Save, .abstract = true)
    class GameData : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        static GameData* GetOrCreate(Level::Level& level, const Reflection::TypeInfo& type);
    };
}
