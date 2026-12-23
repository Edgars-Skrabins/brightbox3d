#include "PlatformerCoin.h"

#include "Core/Debug.h"
#include "Level/LevelObject.h"
#include "Physics/CollisionInfo.h"
#include "PlatformerHero.h"

void PlatformerCoin::OnTriggerEnter(const CollisionInfo& collision)
{
    if (BrightBox3D::Reflection::Cast<PlatformerHero>(collision.other))
    {
        BrightBox3D::Debug::Log("Coin collected");
        GetOwner()->Destroy();
    }
}
