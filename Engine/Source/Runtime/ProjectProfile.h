#pragma once

#include "Reflection/Macros.h"
#include "Rendering/SortingLayers.h"

#include <cstdint>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    BrightEnum()
    enum class ProjectKind
    {
        Game3D,
        Game2D
    };

    namespace ProjectProfile
    {
        void Apply(ProjectKind kind, const std::vector<std::string>& layerNames, const std::vector<int32_t>& layerIds);
    }
}
