#pragma once

#include "Level/LevelObjectComponent.h"
#include "PlatformerCategories.h"

BrightClass(.category = Platformer)
class PlatformerPatrol : public DeimosForge::Level::LevelObjectComponent
{
    BrightBody()
public:
    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

private:
    BrightProperty(.edit = Edit::Anywhere, .category = Movement)
    float m_distance = 3.0f;

    BrightProperty(.edit = Edit::Anywhere, .category = Movement)
    float m_speed = 2.0f;

    float m_start = 0.0f;
    float m_direction = 1.0f;
};
