#pragma once

#include "Core/Result.h"

namespace BrightBox3D::Runtime
{
    class Project;

    Core::Result<int> MigrateLegacyLevelObjectAssets(const Project& project);
}
