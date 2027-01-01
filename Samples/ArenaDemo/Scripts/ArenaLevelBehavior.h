#pragma once

#include "ArenaCategories.h"
#include "Level/LevelBehavior.h"

DeimosClass(.category = Arena)
class ArenaLevelBehavior : public DeimosForge::Level::LevelBehavior
{
    DeimosBody()
public:
    void OnGameStart() override;
};
