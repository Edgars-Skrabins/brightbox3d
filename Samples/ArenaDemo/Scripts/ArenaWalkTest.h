#pragma once

#include "Framework/GameTest.h"

DeimosClass()
class ArenaWalkTest : public DeimosForge::Framework::GameTest
{
    DeimosBody()
public:
    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

private:
    float m_startZ = 0.0f;
    int m_frames = 0;
};
