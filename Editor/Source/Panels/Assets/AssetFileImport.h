#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Editor::AssetFileImport
{
    void ImportFiles(const std::vector<std::filesystem::path>& files, const std::string& folder);
}
