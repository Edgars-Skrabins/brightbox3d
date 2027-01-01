#pragma once

#include "Panels/Assets/AssetsPanelState.h"

#include <string>

namespace DeimosForge::Editor
{
    class EditorApplication;
}

namespace DeimosForge::Editor::AssetsContextMenu
{
    void DrawCreateMenu(EditorApplication& application, const std::string& folder);
    void Draw(EditorApplication& application, AssetsPanelState& state, const AssetsTarget& target);
}
