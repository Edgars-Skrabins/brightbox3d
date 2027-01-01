#pragma once

#include "ArenaCategories.h"
#include "Framework/GameStateBase.h"

DeimosClass(.category = Arena)
class ArenaGameState : public DeimosForge::Framework::GameStateBase
{
    DeimosBody()
public:
    void OnGameUpdate(float deltaTime) override;
    void ResetScore();

private:
    DeimosUIProperty(.access = UIAccess::Read)
    int m_score = 0;

    float m_elapsed = 0.0f;
};
