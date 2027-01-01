#pragma once

#include "ArenaCategories.h"
#include "Level/LevelBehavior.h"

BrightClass(.category = Arena)
class ArenaLevelBehavior : public DeimosForge::Level::LevelBehavior
{
    BrightBody()
public:
    void OnGameStart() override;
};
