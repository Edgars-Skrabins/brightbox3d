#pragma once

#include "Framework/PlayableLevelObject.h"
#include "PlatformerCategories.h"
#include "Rendering/SpriteAnimation.h"

BrightClass(.category = Platformer)
class PlatformerHero : public BrightBox3D::Framework::PlayableLevelObject
{
    BrightBody()
public:
    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

private:
    bool IsOnGround() const;

    BrightProperty(.edit = Edit::DefaultsOnly, .category = Movement)
    float m_moveSpeed = 6.0f;

    BrightProperty(.edit = Edit::DefaultsOnly, .category = Movement)
    float m_jumpSpeed = 9.0f;

    BrightProperty(.edit = Edit::DefaultsOnly, .category = Animation)
    BrightBox3D::Assets::AssetReference<BrightBox3D::Rendering::SpriteAnimation> m_idle;

    BrightProperty(.edit = Edit::DefaultsOnly, .category = Animation)
    BrightBox3D::Assets::AssetReference<BrightBox3D::Rendering::SpriteAnimation> m_run;

    bool m_wasOnGround = false;
};
