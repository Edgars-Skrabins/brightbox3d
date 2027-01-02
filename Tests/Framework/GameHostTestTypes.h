#pragma once

#include "Framework/Game.h"
#include "Framework/GameTest.h"
#include "Level/LevelBehavior.h"

namespace DeimosForge::Tests
{
    DeimosClass()
    class OpeningBehavior : public Level::LevelBehavior
    {
        DeimosBody()
    public:
        void OnGameStart() override { Framework::Game::OpenLevel(s_next); }

        static inline Assets::AssetReference<Level::LevelAsset> s_next;
    };

    DeimosClass()
    class SavingBehavior : public Level::LevelBehavior
    {
        DeimosBody()
    public:
        void OnGameEnd() override { s_saved = static_cast<bool>(Framework::Game::Save("end")); }

        static inline bool s_saved = false;
    };

    DeimosClass()
    class CountingTest : public Framework::GameTest
    {
        DeimosBody()
    public:
        void OnGameStart() override { ++m_starts; }
        void OnGameUpdate(float deltaTime) override { ++m_updates; }

        int m_starts = 0;
        int m_updates = 0;
    };
}
