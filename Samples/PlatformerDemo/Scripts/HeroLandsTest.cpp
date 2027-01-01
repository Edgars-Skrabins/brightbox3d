#include "HeroLandsTest.h"

#include "Level/Level.h"
#include "PlatformerHero.h"

void HeroLandsTest::OnGameUpdate(float)
{
    auto* hero = GetLevel()->FindObjectOfType<PlatformerHero>();
    Expect(hero != nullptr, "The Level has no hero");
    if (!hero || hero->IsOnGround())
    {
        Finish();
    }
}
