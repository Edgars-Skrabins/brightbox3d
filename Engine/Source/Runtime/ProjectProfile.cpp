#include "Runtime/ProjectProfile.h"

#include "Physics/Rigidbody.h"
#include "Rendering/TextureImportSettings.h"

#include <algorithm>

namespace DeimosForge::Runtime::ProjectProfile
{
    void Apply(ProjectKind kind, const std::vector<std::string>& layerNames, const std::vector<int32_t>& layerIds)
    {
        bool is2D = kind == ProjectKind::Game2D;
        Physics::Rigidbody::SetDefaultMotionPlane(is2D ? Physics::MotionPlane::XY : Physics::MotionPlane::Free);
        Rendering::TextureImportSettings::SetProfile(is2D ? Rendering::TextureProfile::PixelArt : Rendering::TextureProfile::Default);
        std::vector<Rendering::SortingLayer> layers;
        for (size_t index = 0; index < std::min(layerNames.size(), layerIds.size()); ++index)
        {
            layers.push_back({ layerIds[index], layerNames[index] });
        }
        Rendering::SortingLayers::Get().SetLayers(std::move(layers));
    }
}
