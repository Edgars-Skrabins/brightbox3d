#pragma once

#include "Core/Guid.h"
#include "Reflection/EngineObject.h"
#include "Runtime/ProjectProfile.h"

#include <string>

namespace DeimosForge::Runtime
{
    BrightClass()
    class ProjectSettings : public Reflection::EngineObject
    {
        BrightBody()
    public:
        BrightProperty()
        std::string name;

        BrightProperty()
        std::string engineVersion;

        BrightProperty()
        std::string gameModule;

        BrightProperty()
        Core::Guid startupLevel;

        BrightProperty()
        float fixedTimeStep = 1.0f / 60.0f;

        BrightProperty()
        bool autoHotReload = true;

        BrightProperty()
        ProjectKind kind = ProjectKind::Game3D;

        BrightProperty()
        std::vector<std::string> sortingLayerNames;

        BrightProperty()
        std::vector<int32_t> sortingLayerIds;
    };
}
