#pragma once

#include "ArenaCategories.h"
#include "Framework/PlayableLevelObject.h"

DeimosClass(.category = Arena)
class ArenaPlayer : public DeimosForge::Framework::PlayableLevelObject
{
    DeimosBody()
public:
    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

private:
    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Movement)
    float m_moveSpeed = 6.0f;

    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Movement)
    float m_lookSensitivity = 0.15f;

    DeimosProperty(.edit = Edit::DefaultsOnly, .category = Movement)
    float m_gamepadLookSpeed = 120.0f;

    DeimosProperty(.edit = Edit::Visible, .category = Stats)
    DeimosUIProperty(.access = UIAccess::Read)
    int m_health = 100;

    DeimosUIProperty(.access = UIAccess::Read)
    float m_maxHealth = 100.0f;

    DeimosUIProperty(.access = UIAccess::Write)
    std::string m_playerName = "Arena Hero";
};
