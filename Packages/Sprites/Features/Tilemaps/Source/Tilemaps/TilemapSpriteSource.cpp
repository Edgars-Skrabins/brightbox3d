#include "Tilemaps/TilemapSpriteSource.h"

#include "Core/Hash.h"
#include "Level/Level.h"
#include "Sprites/SpriteUv.h"
#include "Tilemaps/Tilemap.h"

#include <algorithm>

namespace DeimosForge::Tilemaps
{
    namespace
    {
        constexpr uint64_t UnusedChunkFrames = 120;
    }

    TilemapSpriteSource::TilemapSpriteSource(const Rendering::RenderPassResources& resources) : m_device(resources.device), m_resources(resources.resources), m_statistics(resources.statistics)
    {
    }

    void TilemapSpriteSource::Collect(const Level::Level& level, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<Sprites::SpriteItem>& items)
    {
        ++m_frame;
        for (Tilemap* tilemap : level.FindComponentsOfType<Tilemap>())
        {
            CollectTilemap(*tilemap, view, frustum, items);
        }
        ReleaseUnusedChunks();
    }

    void TilemapSpriteSource::CollectTilemap(const Tilemap& tilemap, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<Sprites::SpriteItem>& items)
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
        Core::Result<std::shared_ptr<Sprites::SpriteSheet>> sheet = (*tileSet)->m_sheet.Load();
        if (!sheet)
        {
            Assets::ReportLoadFailure(sheet.GetError());
            return;
        }
        std::optional<Math::Vector2> textureSize = Sprites::LoadTextureSize(**sheet);
        std::optional<Sprites::SpriteMaterial> material = textureSize ? Sprites::ResolveSpriteMaterial(m_resources, (*sheet).get(), tilemap.IsLit()) : std::nullopt;
        if (!material)
        {
            return;
        }
        const float sizes[] = { textureSize->x, textureSize->y, tilemap.GetCellSize().x, tilemap.GetCellSize().y };
        uint64_t layoutHash = Core::HashCombine((*sheet)->GetLayoutHash(), Core::HashBytes(sizes, sizeof(sizes)));
        Sprites::SpriteItem item;
        item.material = *material;
        item.world = tilemap.GetTransform().GetWorldMatrix();
        item.color = tilemap.GetColor();
        item.order = { Sprites::SortingLayers::Get().GetOrder(tilemap.GetSortingLayer()), tilemap.GetOrderInLayer(), Sprites::GetSpriteNearness(tilemap.GetTransform().GetPosition(), view), tilemap.GetOwner()->GetId().low, 0 };
        for (const auto& [position, chunk] : tilemap.GetChunks())
        {
            ++item.order.part;
            Math::Bounds bounds = tilemap.GetChunkBounds(position);
            if (!Sprites::IsSpriteVisible(frustum, bounds.Transformed(item.world)))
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

    const TilemapSpriteSource::ChunkBuffer& TilemapSpriteSource::GetChunkBuffer(const Tilemap& tilemap, const TileChunk& chunk, const Math::Vector2& origin, const Sprites::SpriteSheet& sheet, const Math::Vector2& textureSize, uint64_t layoutHash)
    {
        auto [it, created] = m_chunks.try_emplace(Core::HashCombine(chunk.revision, layoutHash));
        ChunkBuffer& buffer = it->second;
        buffer.lastUsed = m_frame;
        if (!created)
        {
            return buffer;
        }
        std::vector<Sprites::SpriteVertex> vertices;
        const Math::Vector2& cell = tilemap.GetCellSize();
        for (int32_t index = 0; index < static_cast<int32_t>(chunk.tiles.size()); ++index)
        {
            std::optional<Sprites::SpriteFrame> frame = sheet.GetFrame(chunk.tiles[static_cast<size_t>(index)], textureSize);
            if (!frame)
            {
                continue;
            }
            float left = origin.x + static_cast<float>(index % TileChunkSize) * cell.x;
            float bottom = origin.y + static_cast<float>(index / TileChunkSize) * cell.y;
            const Math::Vector3 corners[Sprites::VerticesPerSprite] = { { left, bottom, 0.0f }, { left, bottom + cell.y, 0.0f }, { left + cell.x, bottom + cell.y, 0.0f }, { left + cell.x, bottom, 0.0f } };
            Sprites::SpriteUv uv = Sprites::MakeSpriteUv(*frame, textureSize);
            vertices.resize(vertices.size() + Sprites::VerticesPerSprite);
            Sprites::WriteSpriteQuad(&vertices[vertices.size() - Sprites::VerticesPerSprite], corners, uv.minimum, uv.maximum, Math::Color::White());
        }
        buffer.sprites = static_cast<uint32_t>(vertices.size() / Sprites::VerticesPerSprite);
        if (buffer.sprites > 0)
        {
            RHI::BufferDesc desc{ vertices.size() * sizeof(Sprites::SpriteVertex), RHI::BufferUsage::Vertex, false, "TileChunk" };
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
                Sprites::SpriteSource::GetFactories().Register<TilemapSpriteSource>();
            }
        };

        Registration s_registration;
    }
}
