#include "Tilemaps/TileSet.h"

#include "Rendering/ReflectedAssetImporter.h"

#include <algorithm>

namespace DeimosForge::Tilemaps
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

    namespace
    {
        struct Registration
        {
            Registration()
            {
                Assets::AssetDatabase::Get().RegisterImporter(Assets::AssetType::TileSet, std::make_shared<Rendering::ReflectedAssetImporter<TileSet>>(), DEIMOS_MODULE_NAME);
            }
        };

        Registration s_registration;
    }
}
