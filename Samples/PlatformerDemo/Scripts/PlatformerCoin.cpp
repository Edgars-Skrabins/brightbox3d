#include "PlatformerCoin.h"

#include "Core/Debug.h"
#include "Framework/Game.h"
#include "Level/LevelObject.h"
#include "Physics/CollisionInfo.h"
#include "PlatformerHero.h"
#include "PlatformerProgress.h"

#include <string>

void PlatformerCoin::OnTriggerEnter(const CollisionInfo& collision)
{
    if (DeimosForge::Reflection::Cast<PlatformerHero>(collision.other))
    {
        int coins = ++DeimosForge::Framework::Game::GetData<PlatformerProgress>()->m_coins;
        DeimosForge::Debug::Log("Coins: " + std::to_string(coins));
        GetOwner()->Destroy();
    }
}
