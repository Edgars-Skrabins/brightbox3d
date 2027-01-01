#include "TileBrush.h"

#include <algorithm>
#include <cstdlib>
#include <set>

namespace DeimosForge::Editor::TileBrush
{
    using Rendering::TileChunk;
    using Rendering::TileChunkSize;
    using Rendering::Tilemap;
    using Rendering::TilePosition;

    namespace
    {
        constexpr int64_t MaxTiles = 1 << 20;

        struct TileArea
        {
            TilePosition minimum;
            TilePosition maximum;

            bool Contains(const TilePosition& tile) const { return tile.x >= minimum.x && tile.y >= minimum.y && tile.x <= maximum.x && tile.y <= maximum.y; }
        };

        TileArea FillArea(const Tilemap& tilemap, const TilePosition& start)
        {
            TilePosition first = TileChunk::PositionOf(start);
            TileArea chunks{ first, first };
            for (const auto& [position, chunk] : tilemap.GetChunks())
            {
                chunks.minimum = { std::min(chunks.minimum.x, position.x), std::min(chunks.minimum.y, position.y) };
                chunks.maximum = { std::max(chunks.maximum.x, position.x), std::max(chunks.maximum.y, position.y) };
            }
            return { { chunks.minimum.x * TileChunkSize, chunks.minimum.y * TileChunkSize }, { (chunks.maximum.x + 1) * TileChunkSize - 1, (chunks.maximum.y + 1) * TileChunkSize - 1 } };
        }
    }

    std::vector<TilePosition> Line(const TilePosition& from, const TilePosition& to)
    {
        std::vector<TilePosition> tiles;
        int32_t distanceX = std::abs(to.x - from.x);
        int32_t distanceY = -std::abs(to.y - from.y);
        int32_t stepX = from.x < to.x ? 1 : -1;
        int32_t stepY = from.y < to.y ? 1 : -1;
        int32_t error = distanceX + distanceY;
        TilePosition current = from;
        tiles.push_back(current);
        while (current != to)
        {
            int32_t doubled = error * 2;
            if (doubled >= distanceY)
            {
                error += distanceY;
                current.x += stepX;
            }
            if (doubled <= distanceX)
            {
                error += distanceX;
                current.y += stepY;
            }
            tiles.push_back(current);
        }
        return tiles;
    }

    std::vector<TilePosition> Rectangle(const TilePosition& from, const TilePosition& to)
    {
        TileArea area{ { std::min(from.x, to.x), std::min(from.y, to.y) }, { std::max(from.x, to.x), std::max(from.y, to.y) } };
        std::vector<TilePosition> tiles;
        int64_t count = (static_cast<int64_t>(area.maximum.x) - area.minimum.x + 1) * (static_cast<int64_t>(area.maximum.y) - area.minimum.y + 1);
        if (count > MaxTiles)
        {
            return tiles;
        }
        for (int32_t y = area.minimum.y; y <= area.maximum.y; ++y)
        {
            for (int32_t x = area.minimum.x; x <= area.maximum.x; ++x)
            {
                tiles.push_back({ x, y });
            }
        }
        return tiles;
    }

    std::vector<TilePosition> Fill(const Tilemap& tilemap, const TilePosition& start)
    {
        TileArea area = FillArea(tilemap, start);
        int32_t replaced = tilemap.GetTile(start);
        std::set<TilePosition> visited{ start };
        std::vector<TilePosition> tiles{ start };
        for (size_t index = 0; index < tiles.size(); ++index)
        {
            TilePosition tile = tiles[index];
            for (const TilePosition& next : { TilePosition{ tile.x + 1, tile.y }, TilePosition{ tile.x - 1, tile.y }, TilePosition{ tile.x, tile.y + 1 }, TilePosition{ tile.x, tile.y - 1 } })
            {
                if (area.Contains(next) && tilemap.GetTile(next) == replaced && visited.insert(next).second)
                {
                    tiles.push_back(next);
                }
            }
            if (static_cast<int64_t>(tiles.size()) > MaxTiles)
            {
                return {};
            }
        }
        return tiles;
    }

    void Apply(Tilemap& tilemap, const std::vector<TilePosition>& positions, int32_t tile)
    {
        std::vector<Rendering::TileChange> changes;
        changes.reserve(positions.size());
        for (const TilePosition& position : positions)
        {
            changes.push_back({ position, tile });
        }
        tilemap.SetTiles(changes);
    }
}
