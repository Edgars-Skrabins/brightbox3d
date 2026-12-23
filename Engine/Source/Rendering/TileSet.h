#pragma once

#include "Rendering/SpriteSheet.h"

#include <cstdint>
#include <vector>

namespace BrightBox3D::Rendering
{
    BrightClass()
    class TileSet : public Assets::Asset
    {
        BrightBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::TileSet;

        bool IsSolid(int32_t tile) const;
        void ToggleSolid(int32_t tile);

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Tiles)
        Assets::AssetReference<SpriteSheet> m_sheet;

        BrightProperty(.edit = Edit::Hidden, .category = Categories::Tiles)
        std::vector<int32_t> m_solidTiles;
    };
}
