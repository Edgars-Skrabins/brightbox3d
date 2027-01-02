#include "Panels/TilePalettePanel.h"

#include "EditorApplication.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "Reflection/ActiveModules.h"
#include "Theme.h"
#include "Widgets/PackageHint.h"
#include "Widgets/SpriteSheetView.h"

#include <iterator>

namespace DeimosForge::Editor
{
    namespace
    {
        struct TileToolInfo
        {
            Icon icon;
            EditorText tooltip;
        };

        constexpr TileToolInfo Tools[] = {
            { Icon::MousePointer2, EditorText::TileToolNone },
            { Icon::Paintbrush, EditorText::TileToolPaint },
            { Icon::Eraser, EditorText::TileToolErase },
            { Icon::SquareDashed, EditorText::TileToolRectangle },
            { Icon::PaintBucket, EditorText::TileToolFill },
            { Icon::Pipette, EditorText::TileToolPick }
        };

        static_assert(std::size(Tools) == static_cast<size_t>(TileTool::Count));

        bool ChoosesTile(TileTool tool)
        {
            return tool == TileTool::Paint || tool == TileTool::Rectangle || tool == TileTool::Fill;
        }
    }

    TilePalettePanel::TilePalettePanel(EditorApplication& application, int instanceIndex) : EditorPanel(EditorWindow::TilePalette, instanceIndex), m_application(application)
    {
    }

    void TilePalettePanel::DrawTools()
    {
        for (size_t index = 0; index < std::size(Tools); ++index)
        {
            TileTool tool = static_cast<TileTool>(index);
            bool selected = tool == m_tool;
            if (index > 0)
            {
                ImGui::SameLine();
            }
            if (selected)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, EditorColorVec4(EditorColor::Accent));
            }
            if (IconButton(Tools[index].icon, Tools[index].tooltip))
            {
                m_tool = tool;
            }
            if (selected)
            {
                ImGui::PopStyleColor();
            }
        }
    }

    void TilePalettePanel::DrawTiles()
    {
        Level::LevelObject* object = m_application.GetContext().GetSelectionService().GetPrimarySelection();
        const auto* tilemap = object ? object->GetComponent<Tilemaps::Tilemap>() : nullptr;
        if (!tilemap)
        {
            ImGui::TextWrapped("%s", Text(EditorText::SelectTilemapHint));
            return;
        }
        Core::Result<std::shared_ptr<Tilemaps::TileSet>> tileSet = tilemap->GetTileSet().Load();
        if (!tileSet)
        {
            Assets::ReportLoadFailure(tileSet.GetError());
            ImGui::TextWrapped("%s", Text(EditorText::AssignTileSetHint));
            return;
        }
        Core::Result<std::shared_ptr<Sprites::SpriteSheet>> sheet = (*tileSet)->m_sheet.Load();
        if (!sheet)
        {
            Assets::ReportLoadFailure(sheet.GetError());
            ImGui::TextWrapped("%s", Text(EditorText::AssignSheetHint));
            return;
        }
        auto highlight = [&](int32_t tile) { return tile == m_tile ? std::optional(EditorColorU32(EditorColor::Accent)) : std::nullopt; };
        if (std::optional<int32_t> clicked = SpriteSheetView::Draw(m_application, **sheet, highlight))
        {
            m_tile = *clicked;
            if (!ChoosesTile(m_tool))
            {
                m_tool = TileTool::Paint;
            }
        }
    }

    void TilePalettePanel::Draw()
    {
        if (BeginWindow())
        {
            if (!PackageHint::Draw(Reflection::ActiveModules::GetMissingPackage(Tilemaps::Tilemap::StaticType().GetModuleName())))
            {
                DrawTools();
                ImGui::Separator();
                DrawTiles();
            }
        }
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
        {
            m_application.SetActivePanel(*this);
        }
        ImGui::End();
    }
}
