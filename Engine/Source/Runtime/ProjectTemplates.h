#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace DeimosForge::Runtime
{
    class Project;
}

namespace DeimosForge::Runtime::ProjectTemplates
{
    inline constexpr const char* GeneratedMarker = "deimos_add_game_module";

    std::optional<std::string> GameCMakeLists(const Project& project, const std::filesystem::path& sdk);
    std::optional<std::string> GitIgnore();
}
