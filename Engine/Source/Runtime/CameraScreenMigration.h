#pragma once

#include "Core/Result.h"

namespace DeimosForge::Runtime
{
    class Project;

    Core::Result<void> MoveCameraScreens(Project& project);
}
