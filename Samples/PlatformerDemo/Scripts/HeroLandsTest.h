#pragma once

#include "Framework/GameTest.h"

DeimosClass()
class HeroLandsTest : public DeimosForge::Framework::GameTest
{
    DeimosBody()
public:
    void OnGameUpdate(float deltaTime) override;
};
