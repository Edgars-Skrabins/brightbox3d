#include "Rendering/Tilemap.h"

#include "Core/EngineText.h"
#include "Core/Hash.h"
#include "Core/Log.h"
#include "Level/LevelObject.h"
#include "Rendering/TileBoxes.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <set>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr float MinimumCellSize = 0.001f;
        constexpr float BoxDepth = 1.0f;

        uint64_t NextRevision()
        {
            static std::atomic<uint64_t> revision = 0;
            return ++revision;
        }

        std::shared_ptr<TileSet> LoadTileSet(const Assets::AssetReference<TileSet>& reference)
        {
            Core::Result<std::shared_ptr<TileSet>> tileSet = reference.Load();
            if (!tileSet)
            {
                Assets::ReportLoadFailure(tileSet.GetError());
                return nullptr;
            }
            return *tileSet;
        }
    }

    void Tilemap::OnPropertiesChanged()
    {
        m_cellSize = { std::max(m_cellSize.x, MinimumCellSize), std::max(m_cellSize.y, MinimumCellSize) };
        m_revision = NextRevision();
        Chunks chunks;
        std::vector<std::string> unreadable;
        for (const std::string& text : m_chunks)
        {
            TileChunk chunk;
            std::optional<TilePosition> position = TileChunk::Decode(text, chunk);
            if (!position || chunks.contains(*position))
            {
                unreadable.push_back(text);
                continue;
            }
            auto existing = m_chunkMap.find(*position);
            if (existing != m_chunkMap.end() && existing->second.encoded == text)
            {
                chunks[*position] = std::move(existing->second);
                continue;
            }
            chunk.revision = NextRevision();
            chunk.encoded = text;
            chunks[*position] = std::move(chunk);
        }
        if (!unreadable.empty() && unreadable != m_unreadableChunks)
        {
            Core::Log::Warning(Core::Text(Core::EngineText::TileChunksUnreadable, unreadable.size(), GetOwner() ? GetOwner()->GetName() : std::string()));
        }
        m_unreadableChunks = std::move(unreadable);
        m_chunkMap = std::move(chunks);
    }

    int32_t Tilemap::GetTile(const TilePosition& position) const
    {
        auto it = m_chunkMap.find(TileChunk::PositionOf(position));
        return it == m_chunkMap.end() ? EmptyTile : it->second.tiles[TileChunk::IndexOf(position)];
    }

    void Tilemap::SetTile(const TilePosition& position, int32_t tile)
    {
        SetTiles({ { position, tile } });
    }

    void Tilemap::SetTiles(const std::vector<TileChange>& changes)
    {
        std::set<TilePosition> changed;
        for (const TileChange& change : changes)
        {
            int32_t tile = std::max(change.tile, EmptyTile);
            TilePosition position = TileChunk::PositionOf(change.position);
            auto it = m_chunkMap.find(position);
            if (it == m_chunkMap.end())
            {
                if (tile == EmptyTile)
                {
                    continue;
                }
                it = m_chunkMap.try_emplace(position).first;
            }
            int32_t& stored = it->second.tiles[TileChunk::IndexOf(change.position)];
            if (stored != tile)
            {
                stored = tile;
                changed.insert(position);
            }
        }
        if (changed.empty())
        {
            return;
        }
        for (const TilePosition& position : changed)
        {
            auto it = m_chunkMap.find(position);
            if (it->second.IsEmpty())
            {
                m_chunkMap.erase(it);
                continue;
            }
            it->second.revision = NextRevision();
            it->second.encoded = it->second.Encode(position);
        }
        StoreChunks();
    }

    void Tilemap::Clear()
    {
        m_chunkMap.clear();
        StoreChunks();
    }

    void Tilemap::StoreChunks()
    {
        m_revision = NextRevision();
        m_chunks.resize(m_chunkMap.size());
        size_t index = 0;
        for (const auto& [position, chunk] : m_chunkMap)
        {
            if (m_chunks[index] != chunk.encoded)
            {
                m_chunks[index] = chunk.encoded;
            }
            ++index;
        }
        m_chunks.insert(m_chunks.end(), m_unreadableChunks.begin(), m_unreadableChunks.end());
    }

    Math::Bounds Tilemap::GetChunkBounds(const TilePosition& chunk) const
    {
        Math::Vector2 size = m_cellSize * static_cast<float>(TileChunkSize);
        Math::Vector3 minimum(static_cast<float>(chunk.x) * size.x, static_cast<float>(chunk.y) * size.y, 0.0f);
        return { minimum, minimum + Math::Vector3(size.x, size.y, 0.0f) };
    }

    Math::Bounds Tilemap::GetLocalBounds() const
    {
        Math::Bounds bounds;
        for (const auto& [position, chunk] : m_chunkMap)
        {
            bounds.Encapsulate(GetChunkBounds(position));
        }
        return bounds;
    }

    TilePosition Tilemap::GetTilePosition(const Math::Vector3& worldPosition) const
    {
        Math::Vector3 local = GetTransform().GetWorldMatrix().Inverse().TransformPoint(worldPosition);
        return { static_cast<int32_t>(std::floor(local.x / m_cellSize.x)), static_cast<int32_t>(std::floor(local.y / m_cellSize.y)) };
    }

    uint64_t Tilemap::GetBoxRevision() const
    {
        std::shared_ptr<TileSet> tileSet = LoadTileSet(m_tileSet);
        uint64_t solids = tileSet ? Core::HashBytes(tileSet->m_solidTiles.data(), tileSet->m_solidTiles.size() * sizeof(int32_t)) : 0;
        return Core::HashCombine(m_revision, solids);
    }

    std::vector<Math::Bounds> Tilemap::BuildBoxes() const
    {
        std::vector<Math::Bounds> boxes;
        std::shared_ptr<TileSet> tileSet = LoadTileSet(m_tileSet);
        if (!tileSet || tileSet->m_solidTiles.empty())
        {
            return boxes;
        }
        for (const TileRectangle& rectangle : MergeTiles(m_chunkMap, [&](int32_t tile) { return tile != EmptyTile && tileSet->IsSolid(tile); }))
        {
            Math::Vector3 minimum(static_cast<float>(rectangle.minimum.x) * m_cellSize.x, static_cast<float>(rectangle.minimum.y) * m_cellSize.y, -BoxDepth * 0.5f);
            Math::Vector3 maximum(static_cast<float>(rectangle.maximum.x) * m_cellSize.x, static_cast<float>(rectangle.maximum.y) * m_cellSize.y, BoxDepth * 0.5f);
            boxes.push_back({ minimum, maximum });
        }
        return boxes;
    }
}
