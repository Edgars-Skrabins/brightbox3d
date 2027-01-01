#pragma once

#include "Panels/Assets/AssetsPanelState.h"

namespace DeimosForge::Editor
{
    class EditorApplication;
}

namespace DeimosForge::Editor::EngineClassesView
{
    void DrawFolderTree(AssetsPanelState& state);
    void DrawBreadcrumbs(AssetsPanelState& state);
    void DrawItems(EditorApplication& application, AssetsPanelState& state);
    void DrawTree(EditorApplication& application, AssetsPanelState& state);
}
