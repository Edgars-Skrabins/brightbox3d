#include "BenchmarkSpawner.h"

#include "BenchmarkIdle.h"
#include "BenchmarkMover.h"
#include "Level/Level.h"
#include "Level/LevelObject.h"
#include "Physics/Collider.h"
#include "Physics/Rigidbody.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/MeshRenderer.h"
#include "Sprites/SpriteAnimator.h"
#include "Sprites/SpriteRenderer.h"

#include <cmath>

using namespace DeimosForge;

namespace
{
    constexpr float MeshSpacing = 1.5f;
    constexpr int BoxesPerRow = 10;
    constexpr float BoxSpacing = 2.0f;
    constexpr float BoxShift = 0.3f;
    constexpr int ShiftedLayers = 3;

    template <typename T>
    T& Add(Level::LevelObject& object)
    {
        return **object.AddComponent<T>();
    }

    void AddMesh(Level::LevelObject& object, const Core::Guid& model)
    {
        Add<Rendering::MeshRenderer>(object).SetModel(Assets::AssetReference<Geometry::ModelAsset>(model));
    }
}

void BenchmarkSpawner::OnGameStart()
{
    for (int index = 0; index < m_count; ++index)
    {
        Level::LevelObject& object = **GetLevel()->CreateObject(Level::LevelObject::StaticType());
        object.GetTransform().SetLocalPosition(GetPosition(index));
        Fill(object, index);
    }
}

void BenchmarkSpawner::Fill(Level::LevelObject& object, int index) const
{
    switch (m_kind)
    {
    case BenchmarkKind::IdleObjects:
        Add<BenchmarkIdle>(object);
        break;
    case BenchmarkKind::MovingMeshes:
        Add<BenchmarkMover>(object);
        [[fallthrough]];
    case BenchmarkKind::StaticMeshes:
        AddMesh(object, index % 2 == 0 ? Rendering::BuiltinAssets::Cube() : Rendering::BuiltinAssets::Sphere());
        break;
    case BenchmarkKind::PhysicsBodies:
        AddMesh(object, Rendering::BuiltinAssets::Cube());
        Add<Physics::Collider>(object);
        Add<Physics::Rigidbody>(object);
        break;
    case BenchmarkKind::Sprites:
        Add<Sprites::SpriteRenderer>(object);
        Add<Sprites::SpriteAnimator>(object).Play(m_animation);
        break;
    }
}

Math::Vector3 BenchmarkSpawner::GetPosition(int index) const
{
    if (m_kind == BenchmarkKind::PhysicsBodies)
    {
        int layer = index / (BoxesPerRow * BoxesPerRow);
        float shift = static_cast<float>(layer % ShiftedLayers) * BoxShift;
        float x = static_cast<float>(index % BoxesPerRow - BoxesPerRow / 2) * BoxSpacing + shift;
        float z = static_cast<float>(index / BoxesPerRow % BoxesPerRow - BoxesPerRow / 2) * BoxSpacing + shift;
        return { x, static_cast<float>(layer + 1) * BoxSpacing, z };
    }
    int perRow = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(m_count))));
    float column = static_cast<float>(index % perRow - perRow / 2);
    float row = static_cast<float>(index / perRow - perRow / 2);
    if (m_kind == BenchmarkKind::Sprites)
    {
        return { column, row, 0.0f };
    }
    return { column * MeshSpacing, 0.0f, row * MeshSpacing };
}
