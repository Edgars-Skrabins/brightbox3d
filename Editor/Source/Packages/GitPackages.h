#pragma once

#include "EditorText.h"

#include <filesystem>
#include <string>

namespace DeimosForge::Runtime
{
    struct ProjectPackage;
}

namespace DeimosForge::Editor::GitPackages
{
    inline constexpr const char* StagingFolder = ".download";

    std::filesystem::path GetFolder(const std::filesystem::path& projectRoot);
    Core::Result<std::string, EditorError> Download(const std::string& url, const std::string& revision, const std::filesystem::path& folder);
    Core::Result<void, EditorError> Install(const std::filesystem::path& projectRoot, const std::filesystem::path& downloaded, const std::string& name);
    Core::Result<void, EditorError> Remove(const std::filesystem::path& projectRoot, const std::string& name);
    Core::Result<void, EditorError> Restore(const std::filesystem::path& projectRoot, const Runtime::ProjectPackage& package);
    bool IsDownloaded(const std::filesystem::path& projectRoot, const Runtime::ProjectPackage& package);
}
