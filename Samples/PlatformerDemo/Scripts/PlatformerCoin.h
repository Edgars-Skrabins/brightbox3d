#pragma once

#include "Level/LevelObjectComponent.h"
#include "PlatformerCategories.h"

BrightClass(.category = Platformer)
class PlatformerCoin : public BrightBox3D::Level::LevelObjectComponent
{
    BrightBody()
public:
    void OnTriggerEnter(const CollisionInfo& collision) override;
};
