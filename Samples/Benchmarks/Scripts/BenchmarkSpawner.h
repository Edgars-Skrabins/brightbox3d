#pragma once

#include "BenchmarkCategories.h"
#include "Level/LevelObjectComponent.h"
#include "Math/Vector3.h"
#include "Sprites/SpriteAnimation.h"

DeimosEnum()
enum class BenchmarkKind
{
    IdleObjects,
    StaticMeshes,
    MovingMeshes,
    PhysicsBodies,
    Sprites
};

DeimosClass(.category = Benchmarks)
class BenchmarkSpawner : public DeimosForge::Level::LevelObjectComponent
{
    DeimosBody()
public:
    void OnGameStart() override;

private:
    void Fill(DeimosForge::Level::LevelObject& object, int index) const;
    DeimosForge::Math::Vector3 GetPosition(int index) const;

    DeimosProperty(.edit = Edit::Anywhere, .category = Benchmarks)
    BenchmarkKind m_kind = BenchmarkKind::IdleObjects;

    DeimosProperty(.edit = Edit::Anywhere, .category = Benchmarks)
    int m_count = 0;

    DeimosProperty(.edit = Edit::Anywhere, .category = Benchmarks)
    DeimosForge::Assets::AssetReference<DeimosForge::Sprites::SpriteAnimation> m_animation;
};
