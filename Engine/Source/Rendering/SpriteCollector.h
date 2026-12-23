#pragma once

#include "Math/Color.h"
#include "Math/Geometry.h"
#include "Math/Matrix4.h"
#include "Math/Vector2.h"
#include "Rendering/RenderStatistics.h"
#include "RHI/Resources.h"

#include <compare>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace BrightBox3D::Level
{
    class Level;
}

namespace BrightBox3D::RHI
{
    class Device;
}

namespace BrightBox3D::Rendering
{
    class GpuResourceCache;
    class SpriteRenderer;
    class SpriteSheet;
    class Tilemap;
    struct RenderView;
    struct TileChunk;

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

    class SpriteCollector
    {
    public:
        SpriteCollector(RHI::Device& device, GpuResourceCache& resources, RenderStatistics& statistics);
        ~SpriteCollector();

        void Collect(const Level::Level* level, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);

    private:
        struct ChunkBuffer
        {
            std::unique_ptr<RHI::Buffer> vertices;
            uint32_t sprites = 0;
            uint64_t lastUsed = 0;
        };

        void CollectSprite(const SpriteRenderer& renderer, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);
        void CollectTilemap(const Tilemap& tilemap, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);
        bool ResolveMaterial(const SpriteSheet* sheet, bool isLit, SpriteMaterial& material);
        const ChunkBuffer& GetChunkBuffer(const Tilemap& tilemap, const TileChunk& chunk, const Math::Vector2& origin, const SpriteSheet& sheet, const Math::Vector2& textureSize, uint64_t layoutHash);
        void ReleaseUnusedChunks();

        RHI::Device& m_device;
        GpuResourceCache& m_resources;
        RenderStatistics& m_statistics;
        std::unordered_map<uint64_t, ChunkBuffer> m_chunks;
        uint64_t m_frame = 0;
    };
}
