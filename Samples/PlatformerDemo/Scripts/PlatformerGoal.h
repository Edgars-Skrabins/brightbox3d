#pragma once

#include "Assets/AssetDatabase.h"
#include "Level/LevelAssets.h"
#include "Level/LevelObjectComponent.h"
#include "PlatformerCategories.h"

DeimosClass(.category = Platformer)
class PlatformerGoal : public DeimosForge::Level::LevelObjectComponent
{
    DeimosBody()
public:
    void OnTriggerEnter(const CollisionInfo& collision) override;

private:
    DeimosProperty(.edit = Edit::Anywhere, .category = Platformer)
    DeimosForge::Assets::AssetReference<DeimosForge::Level::LevelAsset> m_nextLevel;
};
