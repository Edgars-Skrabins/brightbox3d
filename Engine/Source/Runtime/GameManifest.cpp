#include "Runtime/GameManifest.h"

#include "Core/EngineText.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/Project.h"
#include "Serialization/Json.h"
#include "Serialization/ObjectSerializer.h"

namespace DeimosForge::Runtime
{
    void GameManifest::AssignFromProject(const Project& project)
    {
        name = project.GetName();
        gameModule = project.GetGameModuleName();
        packageLibraries.clear();
        for (const EnginePackages::Module& module : EnginePackages::GetAddedModules(project.GetPackages()))
        {
            packageLibraries.push_back(module.library);
        }
        startupLevel = project.GetStartupLevel();
        fixedTimeStep = project.GetFixedTimeStep();
        kind = project.GetKind();
        sortingLayerNames.clear();
        sortingLayerIds.clear();
        for (const SortingLayer& layer : project.GetSortingLayers())
        {
            sortingLayerNames.push_back(layer.name);
            sortingLayerIds.push_back(layer.id);
        }
        Framework::WindowSettings window = project.GetWindowSettings();
        windowWidth = window.width;
        windowHeight = window.height;
        windowResizable = window.resizable;
        windowMode = window.mode;
        vSync = window.vSync;
    }

    Framework::WindowSettings GameManifest::GetWindowSettings() const
    {
        Framework::WindowSettings window{ .width = windowWidth, .height = windowHeight, .resizable = windowResizable, .mode = windowMode, .vSync = vSync };
        window.LimitSize();
        return window;
    }

    void GameManifest::ApplyProfile() const
    {
        ProjectProfile::Apply(kind, sortingLayerNames, sortingLayerIds);
    }

    Core::Result<void> GameManifest::Load(const std::filesystem::path& path)
    {
        Serialization::JsonDocument document;
        if (Core::Result<void> loaded = Serialization::LoadJsonFile(path, document); !loaded)
        {
            return loaded;
        }
        if (!document.IsObject())
        {
            return Core::Error(Core::EngineText::ManifestInvalid);
        }
        Serialization::DeserializeProperties(*this, document);
        return {};
    }

    bool GameManifest::Save(const std::filesystem::path& path) const
    {
        Serialization::JsonDocument document;
        document.SetObject();
        Serialization::SerializeProperties(*this, document, document.GetAllocator());
        return Serialization::SaveJsonFile(path, document);
    }
}
