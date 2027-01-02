#pragma once

#include "Core/Event.h"
#include "Reflection/Macros.h"

#include <cstdint>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    DeimosEnum()
    enum class ProjectKind
    {
        Game3D,
        Game2D
    };

    struct SortingLayer
    {
        int32_t id = 0;
        std::string name;
    };

    namespace ProjectProfile
    {
        Core::Event<ProjectKind, const std::vector<SortingLayer>&>& OnApplied();
        void Apply(ProjectKind kind, const std::vector<std::string>& layerNames, const std::vector<int32_t>& layerIds);
    }
}
