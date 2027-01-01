#include "ObjectBounds.h"

#include "Geometry/ModelAsset.h"
#include "Level/LevelObject.h"
#include "Rendering/MeshRenderer.h"
#include "Rendering/SpriteRenderer.h"
#include "Rendering/Tilemap.h"

namespace DeimosForge::Editor::ObjectBounds
{
    Math::Bounds Local(const Level::LevelObject& object)
    {
        Math::Bounds bounds;
        if (const auto* renderer = object.GetComponent<Rendering::MeshRenderer>())
        {
            auto model = renderer->GetModel().Load();
            if (const Geometry::MeshData* mesh = model ? model->GetMesh(renderer->GetMeshIndex()) : nullptr)
            {
                bounds.Encapsulate(mesh->bounds);
            }
        }
        if (const auto* sprite = object.GetComponent<Rendering::SpriteRenderer>())
        {
            if (std::optional<Rendering::SpriteQuad> quad = sprite->GetQuad())
            {
                bounds.Encapsulate(quad->GetBounds());
            }
        }
        const auto* tilemap = object.GetComponent<Rendering::Tilemap>();
        if (tilemap && !tilemap->GetChunks().empty())
        {
            bounds.Encapsulate(tilemap->GetLocalBounds());
        }
        return bounds;
    }

    Math::Bounds World(const Level::LevelObject& object)
    {
        Math::Bounds bounds = Local(object);
        return bounds.IsValid() ? bounds.Transformed(object.GetTransform().GetWorldMatrix()) : bounds;
    }

    Math::Bounds WorldTree(const Level::LevelObject& object)
    {
        Math::Bounds bounds = World(object);
        for (const Level::LevelObject* child : object.GetChildren())
        {
            Math::Bounds childBounds = WorldTree(*child);
            if (childBounds.IsValid())
            {
                bounds.Encapsulate(childBounds);
            }
        }
        return bounds;
    }
}
