#pragma once

#include "Core/Guid.h"
#include "Core/Result.h"
#include "Framework/WindowSettings.h"
#include "Reflection/EngineObject.h"
#include "Runtime/ProjectProfile.h"

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    class Project;

    DeimosClass()
    class GameManifest : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        static constexpr const char* FileName = "Game.json";
        static constexpr const char* DefaultName = "Game";

        DeimosProperty()
        std::string name = DefaultName;

        DeimosProperty()
        std::string gameModule;

        DeimosProperty()
        std::vector<std::string> packageLibraries;

        DeimosProperty()
        Core::Guid startupLevel;

        DeimosProperty()
        float fixedTimeStep = 1.0f / 60.0f;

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

        Framework::WindowSettings GetWindowSettings() const;
        void AssignFromProject(const Project& project);
        void ApplyProfile() const;
        Core::Result<void> Load(const std::filesystem::path& path);
        bool Save(const std::filesystem::path& path) const;
    };
}
