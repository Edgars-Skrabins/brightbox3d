#pragma once

#include "Sprites/SpriteSource.h"

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace DeimosForge::Tilemaps
{
    class Tilemap;
    struct TileChunk;

    class TilemapSpriteSource final : public Sprites::SpriteSource
    {
    public:
        explicit TilemapSpriteSource(const Rendering::RenderPassResources& resources);

        void Collect(const Level::Level& level, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<Sprites::SpriteItem>& items) override;

    private:
        struct ChunkBuffer
        {
            std::unique_ptr<RHI::Buffer> vertices;
            uint32_t sprites = 0;
            uint64_t lastUsed = 0;
        };

        void CollectTilemap(const Tilemap& tilemap, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<Sprites::SpriteItem>& items);
        const ChunkBuffer& GetChunkBuffer(const Tilemap& tilemap, const TileChunk& chunk, const Math::Vector2& origin, const Sprites::SpriteSheet& sheet, const Math::Vector2& textureSize, uint64_t layoutHash);
        void ReleaseUnusedChunks();

        RHI::Device& m_device;
        Rendering::GpuResourceCache& m_resources;
        Rendering::RenderStatistics& m_statistics;
        std::unordered_map<uint64_t, ChunkBuffer> m_chunks;
        uint64_t m_frame = 0;
    };
}
