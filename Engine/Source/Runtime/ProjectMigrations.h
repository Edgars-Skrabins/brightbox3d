#pragma once

#include "Core/Result.h"
#include "Core/Version.h"

#include <span>

namespace BrightBox3D::Runtime
{
    class Project;

    struct ProjectMigration
    {
        Core::Version version;
        Core::Result<void> (*run)(Project& project);
    };

    std::span<const ProjectMigration> ProjectMigrations();
}
