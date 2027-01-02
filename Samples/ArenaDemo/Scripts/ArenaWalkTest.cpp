#include "ArenaWalkTest.h"

#include "ArenaPlayer.h"
#include "Level/Level.h"

using DeimosForge::Platform::Key;

namespace
{
    constexpr int WalkFrames = 30;
    constexpr float ExpectedDistance = 2.0f;
}

void ArenaWalkTest::OnGameStart()
{
    Press(Key::W);
}

void ArenaWalkTest::OnGameUpdate(float)
{
    auto* player = GetLevel()->FindObjectOfType<ArenaPlayer>();
    Expect(player != nullptr, "The Level has no player");
    if (!player)
    {
        Finish();
        return;
    }
    float z = player->GetTransform().GetPosition().z;
    if (m_frames == 0)
    {
        m_startZ = z;
    }
    if (++m_frames > WalkFrames)
    {
        Expect(z - m_startZ > ExpectedDistance, "Holding W does not move the player forward");
        Finish();
    }
}
