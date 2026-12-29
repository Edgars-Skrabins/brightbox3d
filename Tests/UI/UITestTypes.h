#pragma once

#include "Level/LevelObject.h"
#include "UI/WidgetController.h"

#include <cstdint>
#include <string>

namespace BrightBox3D::Tests
{
    BrightClass()
    class UITestPlayer : public Level::LevelObject
    {
        BrightBody()
    public:
        BrightUIProperty(.access = UIAccess::Read)
        int m_health = 75;

        BrightUIProperty(.access = UIAccess::Read)
        float m_maxHealth = 100.0f;

        BrightUIProperty(.access = UIAccess::Write)
        float m_volume = 0.25f;

        BrightUIProperty(.access = UIAccess::Write)
        bool m_leaveRequested = false;

        BrightUIProperty(.access = UIAccess::Write)
        std::string m_playerName = "Bright";

        BrightUIProperty(.access = UIAccess::Write)
        int m_score = 0;

        BrightUIProperty(.access = UIAccess::Write)
        uint32_t m_coins = 0;

        BrightUIProperty(.access = UIAccess::Write)
        int64_t m_accountId = 0;

        BrightUIProperty(.access = UIAccess::Write)
        double m_distance = 0.0;

        BrightProperty(.edit = Edit::Anywhere)
        int m_notUI = 1;
    };

    BrightClass()
    class CountingController : public UI::WidgetController
    {
        BrightBody()
    public:
        void OnCreated() override { ++s_created; }
        void OnDestroyed() override { ++s_destroyed; }

        static inline int s_created = 0;
        static inline int s_destroyed = 0;
    };
}
