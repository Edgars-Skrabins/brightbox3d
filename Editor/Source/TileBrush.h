#pragma once

#include "Rendering/Tilemap.h"

#include <vector>

namespace BrightBox3D::Editor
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
        std::vector<Rendering::TilePosition> Line(const Rendering::TilePosition& from, const Rendering::TilePosition& to);
        std::vector<Rendering::TilePosition> Rectangle(const Rendering::TilePosition& from, const Rendering::TilePosition& to);
        std::vector<Rendering::TilePosition> Fill(const Rendering::Tilemap& tilemap, const Rendering::TilePosition& start);
        void Apply(Rendering::Tilemap& tilemap, const std::vector<Rendering::TilePosition>& positions, int32_t tile);
    }
}
