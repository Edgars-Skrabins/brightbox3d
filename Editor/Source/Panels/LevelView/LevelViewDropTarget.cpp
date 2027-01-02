#include "Panels/LevelView/LevelViewDropTarget.h"

#include "Assets/AssetDatabase.h"
#include "Core/Log.h"
#include "DragDrop.h"
#include "EditorApplication.h"
#include "EditorText.h"
#include "Picking.h"
#include "Rendering/MaterialAsset.h"
#include "Rendering/MeshRenderer.h"

#include <imgui.h>

namespace DeimosForge::Editor::LevelViewDropTarget
{
    namespace
    {
        constexpr float MaxGroundDistance = 500.0f;
        constexpr float FallbackPlacementDistance = 8.0f;

        std::string StemOf(const std::string& name)
        {
            return name.substr(0, name.find('.'));
        }

        Math::Vector3 PlacementPoint(EditorContext& context, const Math::Ray& ray)
        {
            if (context.GetProjectService().GetProject().Is2D())
            {
                float planeDistance = 0.0f;
                Math::Plane plane{ { 0.0f, 0.0f, 1.0f }, 0.0f };
                return plane.Raycast(ray, planeDistance) ? ray.GetPoint(planeDistance) : ray.GetPoint(FallbackPlacementDistance);
            }
            if (Level::Level* level = context.GetLevelService().GetActiveLevel())
            {
                PickResult hit = PickObject(*level, ray);
                if (hit.object)
                {
                    return hit.point;
                }
            }
            Math::Plane ground{ { 0.0f, 1.0f, 0.0f }, 0.0f };
            float distance = 0.0f;
            if (ground.Raycast(ray, distance) && distance < MaxGroundDistance)
            {
                return ray.GetPoint(distance);
            }
            return ray.GetPoint(FallbackPlacementDistance);
        }

        void AssignMaterial(EditorContext& context, const Core::Guid& material, const Math::Ray& ray)
        {
            Level::Level* level = context.GetLevelService().GetActiveLevel();
            PickResult hit = level ? PickObject(*level, ray) : PickResult{};
            if (!hit.object)
            {
                return;
            }
            if (auto* renderer = hit.object->GetComponent<Rendering::MeshRenderer>())
            {
                Serialization::JsonDocument before;
                ObjectEditService::Snapshot(*hit.object, before);
                renderer->SetMaterial(0, Assets::AssetReference<Rendering::MaterialAsset>(material));
                context.GetUndoService().RecordObjectChange(hit.object->GetId(), before, Text(EditorText::UndoAssignMaterial));
            }
        }

        void DropAsset(EditorApplication& application, const Assets::AssetRecord& record, const Math::Ray& ray)
        {
            if (!Assets::AssetDatabase::Get().GetMissingPackage(record.type).empty())
            {
                return;
            }
            EditorContext& context = application.GetContext();
            Math::Vector3 point = PlacementPoint(context, ray);
            switch (record.type)
            {
            case Assets::AssetType::Model:
                context.GetObjectEditService().CreateModelObject(record.guid, StemOf(record.name), point);
                break;
            case Assets::AssetType::SpriteSheet:
                context.GetObjectEditService().CreateSpriteObject(record.guid, StemOf(record.name), point);
                break;
            case Assets::AssetType::LevelObjectVariant:
                context.GetObjectEditService().InstantiateLevelObject(record.guid, point);
                break;
            case Assets::AssetType::LevelObjectTemplate:
                Core::Log::Warning(Text(EditorText::CreateVariantFirst));
                break;
            case Assets::AssetType::Material:
                AssignMaterial(context, record.guid, ray);
                break;
            case Assets::AssetType::Level:
                application.RequestOpenLevel(record.guid);
                break;
            default:
                break;
            }
        }
    }

    void Handle(EditorApplication& application, const Math::Ray& mouseRay)
    {
        if (!ImGui::BeginDragDropTarget())
        {
            return;
        }
        if (std::optional<Core::Guid> dropped = AcceptPayload(DragDropPayload::Asset))
        {
            if (const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecord(*dropped))
            {
                Assets::AssetRecord copy = *record;
                DropAsset(application, copy, mouseRay);
            }
        }
        ImGui::EndDragDropTarget();
    }
}
