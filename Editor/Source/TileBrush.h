#pragma once

#include "Tilemaps/Tilemap.h"

#include <vector>

namespace DeimosForge::Editor
{
    enum class TileTool
    {
        None,
        Paint,
        Erase,
        Rectangle,
        Fill,
        Pick,
        Count
    };

    namespace TileBrush
    {
        std::vector<Tilemaps::TilePosition> Line(const Tilemaps::TilePosition& from, const Tilemaps::TilePosition& to);
        std::vector<Tilemaps::TilePosition> Rectangle(const Tilemaps::TilePosition& from, const Tilemaps::TilePosition& to);
        std::vector<Tilemaps::TilePosition> Fill(const Tilemaps::Tilemap& tilemap, const Tilemaps::TilePosition& start);
        void Apply(Tilemaps::Tilemap& tilemap, const std::vector<Tilemaps::TilePosition>& positions, int32_t tile);
    }
}
