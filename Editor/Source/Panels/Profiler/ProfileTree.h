#pragma once

#include "Core/Profiler.h"

#include <vector>

namespace DeimosForge::Editor::ProfileTree
{
    void DrawScopes(const std::vector<Core::ProfileNode>& nodes);
    void DrawGpuPasses(const std::vector<Core::ProfileGpuPass>& passes);
}
