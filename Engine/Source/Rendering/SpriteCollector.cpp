#include "Rendering/SpriteCollector.h"

#include "Core/Hash.h"
#include "Level/Level.h"
#include "Rendering/GpuResourceCache.h"
#include "Rendering/RenderView.h"
#include "Rendering/SpriteRenderer.h"
#include "Rendering/SpriteUv.h"
#include "Rendering/Tilemap.h"
#include "RHI/Device.h"

#include <algorithm>

namespace BrightBox3D::Rendering
{
    namespace
    {
        constexpr uint64_t UnusedChunkFrames = 120;
        constexpr float SlabHalfDepth = 0.001f;

        float NearnessOf(const Math::Vector3& position, const RenderView& view)
        {
            return -view.view.TransformPoint(position).z;
        }

        void WriteQuad(SpriteVertex* vertices, const Math::Vector3 (&corners)[VerticesPerSprite], const Math::Vector2& uvMinimum, const Math::Vector2& uvMaximum, const Math::Color& color)
        {
            const Math::Vector2 uvs[VerticesPerSprite] = { { uvMinimum.x, uvMaximum.y }, { uvMinimum.x, uvMinimum.y }, { uvMaximum.x, uvMinimum.y }, { uvMaximum.x, uvMaximum.y } };
            for (uint32_t i = 0; i < VerticesPerSprite; ++i)
            {
                vertices[i] = { { corners[i].x, corners[i].y, corners[i].z }, { uvs[i].x, uvs[i].y }, { color.r, color.g, color.b, color.a } };
            }
        }

        Math::Bounds Thicken(Math::Bounds bounds)
        {
            bounds.minimum.z -= SlabHalfDepth;
            bounds.maximum.z += SlabHalfDepth;
            return bounds;
        }
    }

    SpriteCollector::SpriteCollector(RHI::Device& device, GpuResourceCache& resources, RenderStatistics& statistics) : m_device(device), m_resources(resources), m_statistics(statistics)
    {
    }

    SpriteCollector::~SpriteCollector() = default;

    void SpriteCollector::Collect(const Level::Level* level, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items)
    {
        ++m_frame;
        if (level)
        {
            for (SpriteRenderer* renderer : level->FindComponentsOfType<SpriteRenderer>())
            {
                CollectSprite(*renderer, view, frustum, items);
            }
            for (Tilemap* tilemap : level->FindComponentsOfType<Tilemap>())
            {
                CollectTilemap(*tilemap, view, frustum, items);
            }
        }
        std::ranges::sort(items, {}, &SpriteItem::order);
        ReleaseUnusedChunks();
    }

    bool SpriteCollector::ResolveMaterial(const SpriteSheet* sheet, bool isLit, SpriteMaterial& material)
    {
        material.isLit = isLit;
        material.texture = m_resources.GetWhiteTexture();
        material.sampler = m_resources.GetPointClampSampler();
        if (!sheet)
        {
            return true;
        }
        GpuTexture* texture = m_resources.GetTexture(sheet->m_texture.guid);
        if (!texture)
        {
            return false;
        }
        material.texture = texture->texture.get();
        material.sampler = m_resources.GetSampler(texture->filter, texture->wrap);
        if (GpuTexture* normalMap = isLit ? m_resources.GetTexture(sheet->m_normalMap.guid) : nullptr)
        {
            material.normalMap = normalMap->texture.get();
        }
        return true;
    }

    void SpriteCollector::CollectSprite(const SpriteRenderer& renderer, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items)
    {
        std::optional<SpriteQuad> quad = renderer.GetQuad();
        SpriteItem item;
        if (!quad || !ResolveMaterial(quad->sheet.get(), renderer.IsLit(), item.material))
        {
            return;
        }
        const Math::Matrix4& world = renderer.GetTransform().GetWorldMatrix();
        if (!frustum.Intersects(Thicken(quad->GetBounds().Transformed(world))))
        {
            ++m_statistics.culledObjects;
            return;
        }
        ++m_statistics.visibleObjects;
        const Math::Vector3 corners[VerticesPerSprite] = {
            world.TransformPoint({ quad->minimum.x, quad->minimum.y, 0.0f }),
            world.TransformPoint({ quad->minimum.x, quad->maximum.y, 0.0f }),
            world.TransformPoint({ quad->maximum.x, quad->maximum.y, 0.0f }),
            world.TransformPoint({ quad->maximum.x, quad->minimum.y, 0.0f })
        };
        WriteQuad(item.vertices, corners, quad->uvMinimum, quad->uvMaximum, renderer.GetColor());
        item.order = { SortingLayers::Get().GetOrder(renderer.GetSortingLayer()), renderer.GetOrderInLayer(), NearnessOf(renderer.GetTransform().GetPosition(), view), renderer.GetOwner()->GetId().low, 0 };
        items.push_back(item);
    }

    void SpriteCollector::CollectTilemap(const Tilemap& tilemap, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items)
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
        SpriteItem item;
        if (!textureSize || !ResolveMaterial((*sheet).get(), tilemap.IsLit(), item.material))
        {
            return;
        }
        const float sizes[] = { textureSize->x, textureSize->y, tilemap.GetCellSize().x, tilemap.GetCellSize().y };
        uint64_t layoutHash = Core::HashCombine((*sheet)->GetLayoutHash(), Core::HashBytes(sizes, sizeof(sizes)));
        item.world = tilemap.GetTransform().GetWorldMatrix();
        item.color = tilemap.GetColor();
        item.order = { SortingLayers::Get().GetOrder(tilemap.GetSortingLayer()), tilemap.GetOrderInLayer(), NearnessOf(tilemap.GetTransform().GetPosition(), view), tilemap.GetOwner()->GetId().low, 0 };
        for (const auto& [position, chunk] : tilemap.GetChunks())
        {
            ++item.order.part;
            Math::Bounds bounds = tilemap.GetChunkBounds(position);
            if (!frustum.Intersects(Thicken(bounds.Transformed(item.world))))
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

    const SpriteCollector::ChunkBuffer& SpriteCollector::GetChunkBuffer(const Tilemap& tilemap, const TileChunk& chunk, const Math::Vector2& origin, const SpriteSheet& sheet, const Math::Vector2& textureSize, uint64_t layoutHash)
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
            WriteQuad(&vertices[vertices.size() - VerticesPerSprite], corners, uv.minimum, uv.maximum, Math::Color::White());
        }
        buffer.sprites = static_cast<uint32_t>(vertices.size() / VerticesPerSprite);
        if (buffer.sprites > 0)
        {
            RHI::BufferDesc desc{ vertices.size() * sizeof(SpriteVertex), RHI::BufferUsage::Vertex, false, "TileChunk" };
            buffer.vertices = m_device.CreateBuffer(desc, vertices.data());
        }
        return buffer;
    }

    void SpriteCollector::ReleaseUnusedChunks()
    {
        auto isUnused = [this](const auto& entry) { return m_frame - entry.second.lastUsed > UnusedChunkFrames; };
        if (std::ranges::any_of(m_chunks, isUnused))
        {
            m_device.WaitIdle();
            std::erase_if(m_chunks, isUnused);
        }
    }
}
