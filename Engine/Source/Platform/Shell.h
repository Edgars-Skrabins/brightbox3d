#pragma once

#include "Core/Result.h"

#include <filesystem>
#include <string>

namespace DeimosForge::Platform::Shell
{
    void OpenInCodeEditor(const std::filesystem::path& file, int line);
    void RevealInFileBrowser(const std::filesystem::path& path);
    Core::Result<void> MoveToTrash(const std::filesystem::path& path);
    void ShowError(const std::string& title, const std::string& message);
    std::filesystem::path UserDirectory();
    std::filesystem::path ApplicationDataDirectory();
    void Shutdown();
}
