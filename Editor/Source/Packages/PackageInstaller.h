#pragma once

#include "EditorText.h"

#include <filesystem>
#include <string>

namespace DeimosForge::Editor::PackageInstaller
{
    Core::Result<void, EditorError> Add(const std::filesystem::path& projectRoot, const std::string& address);
    Core::Result<void, EditorError> Remove(const std::filesystem::path& projectRoot, const std::string& name);
}
