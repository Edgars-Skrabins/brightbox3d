#pragma once

#include "Core/Result.h"
#include "Core/Version.h"

#include <span>

namespace DeimosForge::Runtime
{
    class Project;

    struct ProjectMigration
    {
        Core::Version version;
        Core::Result<void> (*run)(Project& project);
    };

    std::span<const ProjectMigration> ProjectMigrations();
}
