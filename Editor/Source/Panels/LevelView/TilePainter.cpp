#include "Panels/LevelView/TilePainter.h"

#include "Core/Log.h"
#include "EditorApplication.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "Panels/TilePalettePanel.h"
#include "Rendering/DebugDraw.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace DeimosForge::Editor
{
    using Tilemaps::Tilemap;
    using Tilemaps::TilePosition;

    namespace
    {
        constexpr float MaxTileCoordinate = 1000000.0f;

        std::optional<TilePosition> TileUnder(const Tilemap& tilemap, const Math::Ray& ray)
        {
            Math::Matrix4 inverse = tilemap.GetTransform().GetWorldMatrix().Inverse();
            Math::Vector3 origin = inverse.TransformPoint(ray.origin);
            Math::Vector3 direction = inverse.TransformDirection(ray.direction);
            if (std::abs(direction.z) < Math::Epsilon)
            {
                return std::nullopt;
            }
            float distance = -origin.z / direction.z;
            Math::Vector3 point = origin + direction * distance;
            float x = std::floor(point.x / tilemap.GetCellSize().x);
            float y = std::floor(point.y / tilemap.GetCellSize().y);
            if (!(distance >= 0.0f) || !(std::abs(x) < MaxTileCoordinate) || !(std::abs(y) < MaxTileCoordinate))
            {
                return std::nullopt;
            }
            return TilePosition{ static_cast<int32_t>(x), static_cast<int32_t>(y) };
        }

        void ApplyArea(Tilemap& tilemap, const std::vector<TilePosition>& tiles, int32_t tile)
        {
            if (tiles.empty())
            {
                Core::Log::Warning(Text(EditorText::TileAreaTooLarge));
                return;
            }
            TileBrush::Apply(tilemap, tiles, tile);
        }

        void DrawOutline(const Tilemap& tilemap, const TilePosition& from, const TilePosition& to)
        {
            const Math::Vector2& cell = tilemap.GetCellSize();
            Math::Vector3 minimum(static_cast<float>(std::min(from.x, to.x)) * cell.x, static_cast<float>(std::min(from.y, to.y)) * cell.y, 0.0f);
            Math::Vector3 maximum(static_cast<float>(std::max(from.x, to.x) + 1) * cell.x, static_cast<float>(std::max(from.y, to.y) + 1) * cell.y, 0.0f);
            Math::Bounds bounds{ minimum, maximum };
            Math::Matrix4 box = Math::Matrix4::Translation(bounds.Center()) * tilemap.GetTransform().GetWorldMatrix();
            Rendering::EditorLineScope scope;
            Rendering::DebugDraw::WireBox(box, bounds.Extents(), EditorPreferences::Get().GetColor(EditorColor::Accent), 0.0f, Rendering::DepthTest::Off);
        }
    }

    Tilemap* TilePainter::GetTilemap() const
    {
        EditorContext& context = m_application.GetContext();
        Level::LevelObject* object = context.GetSelectionService().GetPrimarySelection();
        return object && !context.GetLevelService().IsPlaying() ? object->GetComponent<Tilemap>() : nullptr;
    }

    bool TilePainter::IsActive() const
    {
        TilePalettePanel* palette = m_application.GetTilePalette();
        return m_strokeObject || (palette && palette->GetTool() != TileTool::None && GetTilemap());
    }

    void TilePainter::Update(const Math::Ray& mouseRay, bool hovered)
    {
        TilePalettePanel* palette = m_application.GetTilePalette();
        Tilemap* tilemap = GetTilemap();
        if (!palette || !tilemap || (m_strokeObject && *m_strokeObject != tilemap->GetOwner()->GetId()))
        {
            RecordStroke();
            return;
        }
        std::optional<TilePosition> tile = hovered || m_strokeObject ? TileUnder(*tilemap, mouseRay) : std::nullopt;
        if (tile && hovered && !m_strokeObject && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::GetIO().KeyAlt)
        {
            BeginStroke(*palette, *tilemap, *tile);
        }
        if (m_strokeObject && tile)
        {
            ContinueStroke(*palette, *tilemap, *tile);
        }
        if (tile)
        {
            DrawOutline(*tilemap, m_strokeObject && palette->GetTool() == TileTool::Rectangle ? m_start : *tile, *tile);
        }
        if (m_strokeObject && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            EndStroke(*palette);
        }
    }

    void TilePainter::BeginStroke(TilePalettePanel& palette, Tilemap& tilemap, const TilePosition& tile)
    {
        if (palette.GetTool() == TileTool::Pick)
        {
            if (int32_t picked = tilemap.GetTile(tile); picked != Tilemaps::EmptyTile)
            {
                palette.SetTile(picked);
                palette.SetTool(TileTool::Paint);
            }
            return;
        }
        m_before.SetNull();
        ObjectEditService::Snapshot(*tilemap.GetOwner(), m_before);
        m_strokeObject = tilemap.GetOwner()->GetId();
        m_start = tile;
        m_last = tile;
        if (palette.GetTool() == TileTool::Fill)
        {
            ApplyArea(tilemap, TileBrush::Fill(tilemap, tile), palette.GetTile());
        }
    }

    void TilePainter::ContinueStroke(const TilePalettePanel& palette, Tilemap& tilemap, const TilePosition& tile)
    {
        if (palette.GetTool() == TileTool::Paint || palette.GetTool() == TileTool::Erase)
        {
            TileBrush::Apply(tilemap, TileBrush::Line(m_last, tile), palette.GetTool() == TileTool::Paint ? palette.GetTile() : Tilemaps::EmptyTile);
        }
        m_last = tile;
    }

    void TilePainter::EndStroke(const TilePalettePanel& palette)
    {
        if (palette.GetTool() == TileTool::Rectangle)
        {
            ApplyArea(*GetTilemap(), TileBrush::Rectangle(m_start, m_last), palette.GetTile());
        }
        RecordStroke();
    }

    void TilePainter::RecordStroke()
    {
        if (m_strokeObject)
        {
            m_application.GetContext().GetUndoService().RecordObjectChange(*m_strokeObject, m_before, Text(EditorText::UndoPaintTiles));
            m_strokeObject.reset();
        }
    }
}
