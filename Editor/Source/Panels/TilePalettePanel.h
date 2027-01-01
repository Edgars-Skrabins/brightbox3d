#pragma once

#include "Panels/EditorPanel.h"
#include "TileBrush.h"

namespace DeimosForge::Editor
{
    class EditorApplication;

    class TilePalettePanel : public EditorPanel
    {
    public:
        TilePalettePanel(EditorApplication& application, int instanceIndex);

        void Draw() override;
        TileTool GetTool() const { return m_tool; }
        void SetTool(TileTool tool) { m_tool = tool; }
        int32_t GetTile() const { return m_tile; }
        void SetTile(int32_t tile) { m_tile = tile; }

    private:
        void DrawTools();
        void DrawTiles();

        EditorApplication& m_application;
        TileTool m_tool = TileTool::None;
        int32_t m_tile = 0;
    };
}
