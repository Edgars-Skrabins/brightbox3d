#pragma once

#include "Framework/GameData.h"
#include "PlatformerCategories.h"

DeimosClass(.category = Platformer)
class PlatformerProgress : public DeimosForge::Framework::GameData
{
    DeimosBody()
public:
    DeimosProperty()
    int m_coins = 0;
};
