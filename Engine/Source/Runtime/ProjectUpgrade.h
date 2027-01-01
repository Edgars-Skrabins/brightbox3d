#pragma once

#include "Core/Result.h"
#include "Runtime/ProjectMigrations.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace DeimosForge::Runtime
{
    enum class ProjectCompatibility : uint8_t
    {
        Compatible,
        Older,
        Newer,
        Interrupted
    };

    struct ProjectVersionStatus
    {
        ProjectCompatibility compatibility = ProjectCompatibility::Compatible;
        std::string version;
        std::filesystem::path backup;
    };

    namespace ProjectUpgrade
    {
        Core::Result<ProjectVersionStatus> Inspect(const std::filesystem::path& directory);
        Core::Result<void> RequireCompatible(const std::filesystem::path& directory);
        Core::Result<std::filesystem::path> Upgrade(const std::filesystem::path& directory, std::span<const ProjectMigration> migrations = ProjectMigrations());
        Core::Result<std::filesystem::path> Restore(const std::filesystem::path& directory);
    }
}
