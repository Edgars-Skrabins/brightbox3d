#pragma once

#include "Core/Guid.h"
#include "Math/Geometry.h"
#include "Serialization/Json.h"
#include "Tilemaps/TileChunk.h"

#include <optional>

namespace DeimosForge::Tilemaps
{
    class Tilemap;
}

namespace DeimosForge::Editor
{
    class EditorApplication;
    class TilePalettePanel;

    class TilePainter
    {
    public:
        explicit TilePainter(EditorApplication& application) : m_application(application) {}

        bool IsActive() const;
        void Update(const Math::Ray& mouseRay, bool hovered);

    private:
        Tilemaps::Tilemap* GetTilemap() const;
        void BeginStroke(TilePalettePanel& palette, Tilemaps::Tilemap& tilemap, const Tilemaps::TilePosition& tile);
        void ContinueStroke(const TilePalettePanel& palette, Tilemaps::Tilemap& tilemap, const Tilemaps::TilePosition& tile);
        void EndStroke(const TilePalettePanel& palette);
        void RecordStroke();

        EditorApplication& m_application;
        std::optional<Core::Guid> m_strokeObject;
        Serialization::JsonDocument m_before;
        Tilemaps::TilePosition m_start;
        Tilemaps::TilePosition m_last;
    };
}
