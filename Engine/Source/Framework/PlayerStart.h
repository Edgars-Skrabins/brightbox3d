#pragma once

#include "Framework/Categories.h"
#include "Level/Categories.h"
#include "Level/LevelObject.h"

namespace DeimosForge::Framework
{
    DeimosClass(.category = Categories::Gameplay, .icon = Icon::Flag)
    class PlayerStart : public Level::LevelObject
    {
        DeimosBody()
    public:
        int32_t GetPlayerIndex() const { return m_playerIndex; }

    private:
        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Spawn)
        int32_t m_playerIndex = -1;
    };
}
