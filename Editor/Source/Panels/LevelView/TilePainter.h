#pragma once

#include "Core/Guid.h"
#include "Math/Geometry.h"
#include "Rendering/TileChunk.h"
#include "Serialization/Json.h"

#include <optional>

namespace BrightBox3D::Rendering
{
    class Tilemap;
}

namespace BrightBox3D::Editor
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
        Rendering::Tilemap* GetTilemap() const;
        void BeginStroke(TilePalettePanel& palette, Rendering::Tilemap& tilemap, const Rendering::TilePosition& tile);
        void ContinueStroke(const TilePalettePanel& palette, Rendering::Tilemap& tilemap, const Rendering::TilePosition& tile);
        void EndStroke(const TilePalettePanel& palette);
        void RecordStroke();

        EditorApplication& m_application;
        std::optional<Core::Guid> m_strokeObject;
        Serialization::JsonDocument m_before;
        Rendering::TilePosition m_start;
        Rendering::TilePosition m_last;
    };
}
