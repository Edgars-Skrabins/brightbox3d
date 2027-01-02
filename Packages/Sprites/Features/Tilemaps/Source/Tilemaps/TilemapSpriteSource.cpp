#include "Rendering/TilemapSpriteSource.h"

#include "Core/Hash.h"
#include "Level/Level.h"
#include "Rendering/SpriteUv.h"
#include "Rendering/Tilemap.h"

#include <algorithm>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr uint64_t UnusedChunkFrames = 120;
    }

    TilemapSpriteSource::TilemapSpriteSource(const RenderPassResources& resources) : m_device(resources.device), m_resources(resources.resources), m_statistics(resources.statistics)
    {
    }

    void TilemapSpriteSource::Collect(const Level::Level& level, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items)
    {
        ++m_frame;
        for (Tilemap* tilemap : level.FindComponentsOfType<Tilemap>())
        {
            CollectTilemap(*tilemap, view, frustum, items);
        }
        ReleaseUnusedChunks();
    }

    void TilemapSpriteSource::CollectTilemap(const Tilemap& tilemap, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items)
    {
        if (!tilemap.GetTileSet().IsSet() || tilemap.GetChunks().empty())
        {
            return;
        }
        Core::Result<std::shared_ptr<TileSet>> tileSet = tilemap.GetTileSet().Load();
        if (!tileSet)
        {
            Assets::ReportLoadFailure(tileSet.GetError());
            return;
        }
        if (!(*tileSet)->m_sheet.IsSet())
        {
            return;
        }
        Core::Result<std::shared_ptr<SpriteSheet>> sheet = (*tileSet)->m_sheet.Load();
        if (!sheet)
        {
            Assets::ReportLoadFailure(sheet.GetError());
            return;
        }
        std::optional<Math::Vector2> textureSize = LoadTextureSize(**sheet);
        std::optional<SpriteMaterial> material = textureSize ? ResolveSpriteMaterial(m_resources, (*sheet).get(), tilemap.IsLit()) : std::nullopt;
        if (!material)
        {
            return;
        }
        const float sizes[] = { textureSize->x, textureSize->y, tilemap.GetCellSize().x, tilemap.GetCellSize().y };
        uint64_t layoutHash = Core::HashCombine((*sheet)->GetLayoutHash(), Core::HashBytes(sizes, sizeof(sizes)));
        SpriteItem item;
        item.material = *material;
        item.world = tilemap.GetTransform().GetWorldMatrix();
        item.color = tilemap.GetColor();
        item.order = { SortingLayers::Get().GetOrder(tilemap.GetSortingLayer()), tilemap.GetOrderInLayer(), GetSpriteNearness(tilemap.GetTransform().GetPosition(), view), tilemap.GetOwner()->GetId().low, 0 };
        for (const auto& [position, chunk] : tilemap.GetChunks())
        {
            ++item.order.part;
            Math::Bounds bounds = tilemap.GetChunkBounds(position);
            if (!IsSpriteVisible(frustum, bounds.Transformed(item.world)))
            {
                ++m_statistics.culledObjects;
                continue;
            }
            const ChunkBuffer& buffer = GetChunkBuffer(tilemap, chunk, { bounds.minimum.x, bounds.minimum.y }, **sheet, *textureSize, layoutHash);
            if (buffer.sprites == 0)
            {
                continue;
            }
            ++m_statistics.visibleObjects;
            item.chunk = buffer.vertices.get();
            item.chunkSprites = buffer.sprites;
            items.push_back(item);
        }
    }

    const TilemapSpriteSource::ChunkBuffer& TilemapSpriteSource::GetChunkBuffer(const Tilemap& tilemap, const TileChunk& chunk, const Math::Vector2& origin, const SpriteSheet& sheet, const Math::Vector2& textureSize, uint64_t layoutHash)
    {
        auto [it, created] = m_chunks.try_emplace(Core::HashCombine(chunk.revision, layoutHash));
        ChunkBuffer& buffer = it->second;
        buffer.lastUsed = m_frame;
        if (!created)
        {
            return buffer;
        }
        std::vector<SpriteVertex> vertices;
        const Math::Vector2& cell = tilemap.GetCellSize();
        for (int32_t index = 0; index < static_cast<int32_t>(chunk.tiles.size()); ++index)
        {
            std::optional<SpriteFrame> frame = sheet.GetFrame(chunk.tiles[static_cast<size_t>(index)], textureSize);
            if (!frame)
            {
                continue;
            }
            float left = origin.x + static_cast<float>(index % TileChunkSize) * cell.x;
            float bottom = origin.y + static_cast<float>(index / TileChunkSize) * cell.y;
            const Math::Vector3 corners[VerticesPerSprite] = { { left, bottom, 0.0f }, { left, bottom + cell.y, 0.0f }, { left + cell.x, bottom + cell.y, 0.0f }, { left + cell.x, bottom, 0.0f } };
            SpriteUv uv = MakeSpriteUv(*frame, textureSize);
            vertices.resize(vertices.size() + VerticesPerSprite);
            WriteSpriteQuad(&vertices[vertices.size() - VerticesPerSprite], corners, uv.minimum, uv.maximum, Math::Color::White());
        }
        buffer.sprites = static_cast<uint32_t>(vertices.size() / VerticesPerSprite);
        if (buffer.sprites > 0)
        {
            RHI::BufferDesc desc{ vertices.size() * sizeof(SpriteVertex), RHI::BufferUsage::Vertex, false, "TileChunk" };
            buffer.vertices = m_device.CreateBuffer(desc, vertices.data());
        }
        return buffer;
    }

    void TilemapSpriteSource::ReleaseUnusedChunks()
    {
        auto isUnused = [this](const auto& entry) { return m_frame - entry.second.lastUsed > UnusedChunkFrames; };
        if (std::ranges::any_of(m_chunks, isUnused))
        {
            m_device.WaitIdle();
            std::erase_if(m_chunks, isUnused);
        }
    }

    namespace
    {
        struct Registration
        {
            Registration()
            {
                SpriteSource::GetFactories().Register<TilemapSpriteSource>();
            }
        };

        Registration s_registration;
    }
}
