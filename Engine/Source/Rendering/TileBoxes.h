#pragma once

#include "Rendering/TileChunk.h"

#include <functional>
#include <map>
#include <vector>

namespace DeimosForge::Rendering
{
    struct TileRectangle
    {
        TilePosition minimum;
        TilePosition maximum;
    };

    std::vector<TileRectangle> MergeTiles(const std::map<TilePosition, TileChunk>& chunks, const std::function<bool(int32_t)>& isSolid);
}
