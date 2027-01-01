#pragma once

#include "Framework/PlayableLevelObject.h"
#include "PlatformerCategories.h"
#include "Rendering/SpriteAnimation.h"

DeimosClass(.category = Platformer)
class PlatformerHero : public DeimosForge::Framework::PlayableLevelObject
{
    DeimosBody()
public:
    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

private:
    bool IsOnGround() const;

    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Movement)
    float m_moveSpeed = 6.0f;

    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Movement)
    float m_jumpSpeed = 9.0f;

    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Animation)
    DeimosForge::Assets::AssetReference<DeimosForge::Rendering::SpriteAnimation> m_idle;

    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Animation)
    DeimosForge::Assets::AssetReference<DeimosForge::Rendering::SpriteAnimation> m_run;

    bool m_wasOnGround = false;
};
