#pragma once

#include "Math/Color.h"
#include "Math/Geometry.h"
#include "Math/Matrix4.h"
#include "Math/Vector2.h"
#include "RHI/Resources.h"

#include <compare>
#include <cstdint>
#include <optional>

namespace DeimosForge::Rendering
{
    class GpuResourceCache;
    struct RenderView;
}

namespace DeimosForge::Sprites
{
    class SpriteSheet;

    struct SpriteVertex
    {
        float position[3];
        float uv[2];
        float color[4];
    };

    constexpr uint32_t VerticesPerSprite = 4;
    constexpr uint32_t IndicesPerSprite = 6;

    struct SpriteOrder
    {
        size_t layer = 0;
        int32_t orderInLayer = 0;
        float nearness = 0.0f;
        uint64_t object = 0;
        uint64_t part = 0;

        auto operator<=>(const SpriteOrder& other) const = default;
    };

    struct SpriteMaterial
    {
        RHI::Texture* texture = nullptr;
        RHI::Texture* normalMap = nullptr;
        RHI::Sampler* sampler = nullptr;
        bool isLit = false;

        bool operator==(const SpriteMaterial& other) const = default;
    };

    struct SpriteItem
    {
        SpriteOrder order;
        SpriteMaterial material;
        SpriteVertex vertices[VerticesPerSprite];
        RHI::Buffer* chunk = nullptr;
        uint32_t chunkSprites = 0;
        Math::Matrix4 world;
        Math::Color color = Math::Color::White();
    };

    std::optional<SpriteMaterial> ResolveSpriteMaterial(Rendering::GpuResourceCache& resources, const SpriteSheet* sheet, bool isLit);
    void WriteSpriteQuad(SpriteVertex* vertices, const Math::Vector3 (&corners)[VerticesPerSprite], const Math::Vector2& uvMinimum, const Math::Vector2& uvMaximum, const Math::Color& color);
    bool IsSpriteVisible(const Math::Frustum& frustum, Math::Bounds bounds);
    float GetSpriteNearness(const Math::Vector3& position, const Rendering::RenderView& view);
}
