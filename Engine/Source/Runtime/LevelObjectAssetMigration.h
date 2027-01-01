#pragma once

#include "Core/Result.h"

namespace DeimosForge::Runtime
{
    class Project;

    Core::Result<int> MigrateLegacyLevelObjectAssets(const Project& project);
}
