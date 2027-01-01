#pragma once

#include "ArenaCategories.h"
#include "Framework/GameModeBase.h"

DeimosClass(.category = Arena)
class ArenaGameMode : public DeimosForge::Framework::GameModeBase
{
    DeimosBody()
public:
    ArenaGameMode();

    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

private:
    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Rules)
    float m_roundLength = 120.0f;

    DeimosUIProperty(.access = UIAccess::Read)
    float m_timeRemaining = 120.0f;

    DeimosUIProperty(.access = UIAccess::Write)
    bool m_restartRequested = false;
};
