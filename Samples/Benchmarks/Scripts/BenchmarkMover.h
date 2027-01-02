#pragma once

#include "BenchmarkCategories.h"
#include "Level/LevelObjectComponent.h"
#include "Math/Vector3.h"

DeimosClass(.category = Benchmarks)
class BenchmarkMover : public DeimosForge::Level::LevelObjectComponent
{
    DeimosBody()
public:
    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

private:
    DeimosForge::Math::Vector3 m_start;
};
