#pragma once

#include "Framework/LevelGameplaySettings.h"

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Reflection
{
    class EngineObject;
}

namespace DeimosForge::Framework
{
    class GameModeBase;

    class GameSession
    {
    public:
        static GameModeBase* Start(Level::Level& level);

    private:
        static Reflection::EngineObject* CreateFromSettings(Level::Level& level, GameplaySlot slot);
    };
}
