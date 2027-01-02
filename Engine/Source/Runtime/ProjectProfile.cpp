#include "Runtime/ProjectProfile.h"

#include "Rendering/TextureImportSettings.h"

#include <algorithm>

namespace DeimosForge::Runtime::ProjectProfile
{
    Core::Event<ProjectKind, const std::vector<SortingLayer>&>& OnApplied()
    {
        static auto* event = new Core::Event<ProjectKind, const std::vector<SortingLayer>&>();
        return *event;
    }

    void Apply(ProjectKind kind, const std::vector<std::string>& layerNames, const std::vector<int32_t>& layerIds)
    {
        Rendering::TextureImportSettings::SetProfile(kind == ProjectKind::Game2D ? Rendering::TextureProfile::PixelArt : Rendering::TextureProfile::Default);
        std::vector<SortingLayer> layers;
        for (size_t index = 0; index < std::min(layerNames.size(), layerIds.size()); ++index)
        {
            layers.push_back({ layerIds[index], layerNames[index] });
        }
        OnApplied().Broadcast(kind, layers);
    }
}
