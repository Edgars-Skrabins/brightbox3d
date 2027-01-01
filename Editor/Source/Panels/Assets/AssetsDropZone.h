#pragma once

#include "Panels/Assets/AssetsPanelState.h"

#include <string>

namespace DeimosForge::Editor
{
    class EditorApplication;
}

namespace DeimosForge::Editor::AssetsDropZone
{
    void Draw(EditorApplication& application, AssetsPanelState& state, const std::string& folder);
}
