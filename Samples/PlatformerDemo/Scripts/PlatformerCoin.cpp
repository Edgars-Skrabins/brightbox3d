#include "PlatformerCoin.h"

#include "Core/Debug.h"
#include "Level/LevelObject.h"
#include "Physics/CollisionInfo.h"
#include "PlatformerHero.h"

void PlatformerCoin::OnTriggerEnter(const CollisionInfo& collision)
{
    if (DeimosForge::Reflection::Cast<PlatformerHero>(collision.other))
    {
        DeimosForge::Debug::Log("Coin collected");
        GetOwner()->Destroy();
    }
}
