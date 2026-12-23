#include "Runtime/GameManifest.h"

#include "Core/EngineText.h"
#include "Runtime/Project.h"
#include "Serialization/Json.h"
#include "Serialization/ObjectSerializer.h"

namespace BrightBox3D::Runtime
{
    void GameManifest::AssignFromProject(const Project& project)
    {
        name = project.GetName();
        gameModule = project.GetGameModuleName();
        startupLevel = project.GetStartupLevel();
        fixedTimeStep = project.GetFixedTimeStep();
        kind = project.GetKind();
        sortingLayerNames.clear();
        sortingLayerIds.clear();
        for (const Rendering::SortingLayer& layer : project.GetSortingLayers())
        {
            sortingLayerNames.push_back(layer.name);
            sortingLayerIds.push_back(layer.id);
        }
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
