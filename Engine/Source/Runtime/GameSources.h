#pragma once

#include <filesystem>
#include <vector>

namespace DeimosForge::Runtime
{
    class Project;
}

namespace DeimosForge::Runtime::GameSources
{
    bool IsSource(const std::filesystem::path& path);
    std::vector<std::filesystem::path> FindSources(const std::filesystem::path& directory);
    bool HasSources(const Project& project);
    bool IsModuleCurrent(const Project& project);
}
