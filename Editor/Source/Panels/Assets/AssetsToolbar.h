#pragma once

#include "Panels/Assets/AssetsPanelState.h"

#include <string>

namespace DeimosForge::Editor
{
    class EditorApplication;
}

namespace DeimosForge::Editor::AssetsToolbar
{
    void DrawCreateButton(EditorApplication& application, AssetsPanelState& state);
    void DrawSearch(AssetsPanelState& state);
    void DrawPanelMenu();
}
