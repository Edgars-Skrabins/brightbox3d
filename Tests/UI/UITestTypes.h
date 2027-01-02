#pragma once

#include "Level/Level.h"
#include "Level/LevelObject.h"
#include "UI/WidgetController.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace DeimosForge::Tests
{
    DeimosClass()
    class UITestPlayer : public Level::LevelObject
    {
        DeimosBody()
    public:
        DeimosUIProperty(.access = UIAccess::Read)
        int m_health = 75;

        DeimosUIProperty(.access = UIAccess::Read)
        float m_maxHealth = 100.0f;

        DeimosUIProperty(.access = UIAccess::Write)
        float m_volume = 0.25f;

        DeimosUIProperty(.access = UIAccess::Write)
        bool m_leaveRequested = false;

        DeimosUIProperty(.access = UIAccess::Write)
        std::string m_playerName = "Deimos";

        DeimosUIProperty(.access = UIAccess::Write)
        int m_score = 0;

        DeimosUIProperty(.access = UIAccess::Write)
        uint32_t m_coins = 0;

        DeimosUIProperty(.access = UIAccess::Write)
        int64_t m_accountId = 0;

        DeimosUIProperty(.access = UIAccess::Write)
        double m_distance = 0.0;

        DeimosProperty(.edit = Edit::Anywhere)
        int m_notUI = 1;
    };

    DeimosClass()
    class CountingController : public UI::WidgetController
    {
        DeimosBody()
    public:
        void OnCreated() override { ++s_created; }
        void OnDestroyed() override
        {
            ++s_destroyed;
            std::vector<Level::Level*> levels = Level::Level::GetAllLevels();
            s_hadLevel = std::ranges::find(levels, GetLevel()) != levels.end();
        }

        static inline int s_created = 0;
        static inline int s_destroyed = 0;
        static inline bool s_hadLevel = false;
    };
}
