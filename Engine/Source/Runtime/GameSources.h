#pragma once

#include <filesystem>

namespace DeimosForge::Runtime
{
    class Project;
}

namespace DeimosForge::Runtime::GameSources
{
    bool IsSource(const std::filesystem::path& path);
    bool HasSources(const Project& project);
    bool IsModuleCurrent(const Project& project);
}
