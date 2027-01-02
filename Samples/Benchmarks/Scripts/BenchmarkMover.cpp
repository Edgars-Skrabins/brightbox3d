#include "BenchmarkMover.h"

#include "Level/Level.h"
#include "Level/LevelObject.h"

#include <cmath>

using namespace DeimosForge;

void BenchmarkMover::OnGameStart()
{
    m_start = GetOwner()->GetTransform().GetLocalPosition();
}

void BenchmarkMover::OnGameUpdate(float)
{
    float height = std::sin(GetLevel()->GetTime() + m_start.x);
    GetOwner()->GetTransform().SetLocalPosition(m_start + Math::Vector3(0.0f, height, 0.0f));
}
