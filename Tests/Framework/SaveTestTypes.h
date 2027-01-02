#pragma once

#include "Framework/GameData.h"

#include <string>
#include <vector>

namespace DeimosForge::Tests
{
    DeimosClass()
    class HeroProgress : public Framework::GameData
    {
        DeimosBody()
    public:
        DeimosProperty()
        int m_coins = 0;

        DeimosProperty()
        int m_lives = 3;

        DeimosProperty()
        std::vector<std::string> m_visited;
    };

    DeimosClass()
    class GameOptions : public Framework::GameData
    {
        DeimosBody()
    public:
        DeimosProperty()
        float m_volume = 1.0f;
    };
}
