#pragma once

#include "Level/LevelObjectComponent.h"
#include "PlatformerCategories.h"

BrightClass(.category = Platformer)
class PlatformerCoin : public DeimosForge::Level::LevelObjectComponent
{
    BrightBody()
public:
    void OnTriggerEnter(const CollisionInfo& collision) override;
};
