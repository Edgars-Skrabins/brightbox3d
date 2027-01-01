#pragma once

#include "Rendering/SpriteSheet.h"

#include <cstdint>
#include <vector>

namespace DeimosForge::Rendering
{
    DeimosClass()
    class TileSet : public Assets::Asset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::TileSet;

        bool IsSolid(int32_t tile) const;
        void ToggleSolid(int32_t tile);

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Tiles)
        Assets::AssetReference<SpriteSheet> m_sheet;

        DeimosProperty(.edit = Edit::Hidden, .category = Categories::Tiles)
        std::vector<int32_t> m_solidTiles;
    };
}
