#pragma once

#include "Framework/GameTest.h"

DeimosClass()
class HeroReachesCaveTest : public DeimosForge::Framework::GameTest
{
    DeimosBody()
public:
    void OnGameUpdate(float deltaTime) override;
};
