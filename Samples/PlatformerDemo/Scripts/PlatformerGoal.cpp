#include "PlatformerGoal.h"

#include "Framework/Game.h"
#include "Physics/CollisionInfo.h"
#include "PlatformerHero.h"

void PlatformerGoal::OnTriggerEnter(const CollisionInfo& collision)
{
    if (DeimosForge::Reflection::Cast<PlatformerHero>(collision.other))
    {
        DeimosForge::Framework::Game::OpenLevel(m_nextLevel);
    }
}
