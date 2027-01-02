#pragma once

#include "Rendering/SpriteSource.h"

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace DeimosForge::Rendering
{
    class Tilemap;
    struct TileChunk;

    class TilemapSpriteSource final : public SpriteSource
    {
    public:
        explicit TilemapSpriteSource(const RenderPassResources& resources);

        void Collect(const Level::Level& level, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items) override;

    private:
        struct ChunkBuffer
        {
            std::unique_ptr<RHI::Buffer> vertices;
            uint32_t sprites = 0;
            uint64_t lastUsed = 0;
        };

        void CollectTilemap(const Tilemap& tilemap, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);
        const ChunkBuffer& GetChunkBuffer(const Tilemap& tilemap, const TileChunk& chunk, const Math::Vector2& origin, const SpriteSheet& sheet, const Math::Vector2& textureSize, uint64_t layoutHash);
        void ReleaseUnusedChunks();

        RHI::Device& m_device;
        GpuResourceCache& m_resources;
        RenderStatistics& m_statistics;
        std::unordered_map<uint64_t, ChunkBuffer> m_chunks;
        uint64_t m_frame = 0;
    };
}
