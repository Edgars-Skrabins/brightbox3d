#pragma once

#include "Geometry/BoxSource.h"
#include "Level/LevelObjectComponent.h"
#include "Math/Color.h"
#include "Rendering/Categories.h"
#include "Sprites/SortingLayers.h"
#include "Tilemaps/TileChunk.h"
#include "Tilemaps/TileSet.h"

#include <map>
#include <string>
#include <vector>

namespace DeimosForge::Tilemaps
{
    struct TileChange
    {
        TilePosition position;
        int32_t tile = EmptyTile;
    };

    DeimosClass(.category = Categories::Sprite, .icon = Icon::Grid3x3)
    class Tilemap : public Level::LevelObjectComponent, public Geometry::BoxSource
    {
        DeimosBody()
    public:
        using Chunks = std::map<TilePosition, TileChunk>;

        void OnPropertiesChanged() override;
        std::vector<Math::Bounds> BuildBoxes() const override;
        uint64_t GetBoxRevision() const override;

        int32_t GetTile(const TilePosition& position) const;
        void SetTile(const TilePosition& position, int32_t tile);
        void SetTiles(const std::vector<TileChange>& changes);
        void Clear();
        const Chunks& GetChunks() const { return m_chunkMap; }
        Math::Bounds GetLocalBounds() const;
        Math::Bounds GetChunkBounds(const TilePosition& chunk) const;
        TilePosition GetTilePosition(const Math::Vector3& worldPosition) const;

        const Assets::AssetReference<TileSet>& GetTileSet() const { return m_tileSet; }
        void SetTileSet(const Assets::AssetReference<TileSet>& tileSet) { m_tileSet = tileSet; }
        const Math::Vector2& GetCellSize() const { return m_cellSize; }
        void SetCellSize(const Math::Vector2& size) { m_cellSize = size; OnPropertiesChanged(); }
        const Math::Color& GetColor() const { return m_color; }
        bool IsLit() const { return m_lit; }
        void SetLit(bool lit) { m_lit = lit; }
        int32_t GetSortingLayer() const { return m_sortingLayer; }
        void SetSortingLayer(int32_t layer) { m_sortingLayer = layer; }
        int32_t GetOrderInLayer() const { return m_orderInLayer; }
        void SetOrderInLayer(int32_t order) { m_orderInLayer = order; }

    private:
        void StoreChunks();

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Tiles)
        Assets::AssetReference<TileSet> m_tileSet;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Tiles)
        Math::Vector2 m_cellSize{ 1.0f, 1.0f };

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Tiles)
        Math::Color m_color = Math::Color::White();

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Lighting)
        bool m_lit = false;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sorting, .choices = Choices::SortingLayer)
        int32_t m_sortingLayer = Sprites::SortingLayers::DefaultId;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sorting)
        int32_t m_orderInLayer = 0;

        DeimosProperty(.edit = Edit::Hidden, .category = Categories::Tiles)
        std::vector<std::string> m_chunks;

        Chunks m_chunkMap;
        std::vector<std::string> m_unreadableChunks;
        uint64_t m_revision = 0;
    };
}
