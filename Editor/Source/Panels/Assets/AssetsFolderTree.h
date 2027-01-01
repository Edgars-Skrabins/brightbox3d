#pragma once

#include "Panels/Assets/AssetsPanelState.h"

#include <string>

namespace DeimosForge::Assets
{
    struct AssetRecord;
}

namespace DeimosForge::Editor
{
    class EditorApplication;

    std::string ParentFolder(const std::string& path);
    bool FoldersFirst(const Assets::AssetRecord& a, const Assets::AssetRecord& b);
}

namespace DeimosForge::Editor::AssetsFolderTree
{
    void Draw(EditorApplication& application, AssetsPanelState& state);
}
