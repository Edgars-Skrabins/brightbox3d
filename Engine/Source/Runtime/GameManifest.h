#pragma once

#include "Core/Guid.h"
#include "Core/Result.h"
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

        void AssignFromProject(const Project& project);
        void ApplyProfile() const;
        Core::Result<void> Load(const std::filesystem::path& path);
        bool Save(const std::filesystem::path& path) const;
    };
}
