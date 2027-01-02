#include "Rendering/TileSet.h"

#include <algorithm>

namespace DeimosForge::Rendering
{
    bool TileSet::IsSolid(int32_t tile) const
    {
        return std::ranges::binary_search(m_solidTiles, tile);
    }

    void TileSet::ToggleSolid(int32_t tile)
    {
        auto it = std::ranges::lower_bound(m_solidTiles, tile);
        if (it != m_solidTiles.end() && *it == tile)
        {
            m_solidTiles.erase(it);
        }
        else
        {
            m_solidTiles.insert(it, tile);
        }
    }
}
