#pragma once

#include "Core/Guid.h"
#include "Framework/WindowSettings.h"
#include "Reflection/EngineObject.h"
#include "Runtime/ProjectProfile.h"

#include <string>

namespace DeimosForge::Runtime
{
    DeimosClass()
    class ProjectSettings : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        DeimosProperty()
        std::string name;

        DeimosProperty()
        std::string engineVersion;

        DeimosProperty()
        std::string gameModule;

        DeimosProperty()
        Core::Guid startupLevel;

        DeimosProperty()
        float fixedTimeStep = 1.0f / 60.0f;

        DeimosProperty()
        bool autoHotReload = true;

        DeimosProperty()
        ProjectKind kind = ProjectKind::Game3D;

        DeimosProperty()
        std::vector<std::string> sortingLayerNames;

        DeimosProperty()
        std::vector<int32_t> sortingLayerIds;

        DeimosProperty()
        int windowWidth = 1280;

        DeimosProperty()
        int windowHeight = 720;

        DeimosProperty()
        bool windowResizable = true;

        DeimosProperty()
        Framework::WindowMode windowMode = Framework::WindowMode::Windowed;

        DeimosProperty()
        bool vSync = true;
    };
}
