#include "HeroReachesCaveTest.h"

#include "Framework/Game.h"
#include "Level/Level.h"
#include "PlatformerHero.h"
#include "PlatformerProgress.h"

using DeimosForge::Framework::Game;

void HeroReachesCaveTest::OnGameUpdate(float)
{
    auto* hero = GetLevel()->FindObjectOfType<PlatformerHero>();
    Expect(hero != nullptr, "The Level has no hero");
    if (!hero)
    {
        Finish();
        return;
    }
    if (GetLevel()->GetName() == "Cave")
    {
        Expect(Game::GetData<PlatformerProgress>()->m_coins > 0, "The coins were lost on the way");
        Finish();
        return;
    }
    if (hero->IsOnGround())
    {
        Press(DeimosForge::Platform::Key::A);
    }
}
