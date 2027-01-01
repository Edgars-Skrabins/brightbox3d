#pragma once

#include "Level/LevelObjectComponent.h"
#include "PlatformerCategories.h"

DeimosClass(.category = Platformer)
class PlatformerCoin : public DeimosForge::Level::LevelObjectComponent
{
    DeimosBody()
public:
    void OnTriggerEnter(const CollisionInfo& collision) override;
};
