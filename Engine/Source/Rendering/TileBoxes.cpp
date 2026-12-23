#include "Rendering/TileBoxes.h"

#include <utility>

namespace BrightBox3D::Rendering
{
    namespace
    {
        using Runs = std::map<TilePosition, int32_t>;

        std::map<int32_t, Runs> CollectRows(const std::map<TilePosition, TileChunk>& chunks, const std::function<bool(int32_t)>& isSolid)
        {
            std::map<int32_t, Runs> rows;
            for (const auto& [position, chunk] : chunks)
            {
                for (int32_t row = 0; row < TileChunkSize; ++row)
                {
                    int32_t y = position.y * TileChunkSize + row;
                    for (int32_t column = 0; column < TileChunkSize; ++column)
                    {
                        if (!isSolid(chunk.tiles[static_cast<size_t>(row * TileChunkSize + column)]))
                        {
                            continue;
                        }
                        int32_t start = column;
                        while (column < TileChunkSize && isSolid(chunk.tiles[static_cast<size_t>(row * TileChunkSize + column)]))
                        {
                            ++column;
                        }
                        Runs& runs = rows[y];
                        int32_t left = position.x * TileChunkSize + start;
                        int32_t right = position.x * TileChunkSize + column;
                        if (!runs.empty() && runs.rbegin()->second == left)
                        {
                            runs.rbegin()->second = right;
                        }
                        else
                        {
                            runs[{ left, y }] = right;
                        }
                    }
                }
            }
            return rows;
        }
    }

    std::vector<TileRectangle> MergeTiles(const std::map<TilePosition, TileChunk>& chunks, const std::function<bool(int32_t)>& isSolid)
    {
        std::vector<TileRectangle> rectangles;
        std::map<std::pair<int32_t, int32_t>, size_t> open;
        int32_t previousRow = 0;
        for (const auto& [y, runs] : CollectRows(chunks, isSolid))
        {
            std::map<std::pair<int32_t, int32_t>, size_t> next;
            for (const auto& [start, right] : runs)
            {
                std::pair<int32_t, int32_t> span(start.x, right);
                auto above = open.find(span);
                if (above != open.end() && previousRow + 1 == y)
                {
                    rectangles[above->second].maximum.y = y + 1;
                    next[span] = above->second;
                    continue;
                }
                next[span] = rectangles.size();
                rectangles.push_back({ { start.x, y }, { right, y + 1 } });
            }
            open = std::move(next);
            previousRow = y;
        }
        return rectangles;
    }
}
