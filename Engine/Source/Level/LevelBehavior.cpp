#include "Level/LevelBehavior.h"

#include "Level/Level.h"

namespace DeimosForge::Level
{
    LevelBehavior* LevelBehavior::Get(const Level& level)
    {
        return level.FindEngineObjectOfType<LevelBehavior>();
    }
}
