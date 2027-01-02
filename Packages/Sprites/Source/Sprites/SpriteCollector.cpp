#include "Sprites/SpriteCollector.h"

#include "Level/Level.h"
#include "Rendering/RenderView.h"
#include "Sprites/SpriteRenderer.h"

#include <algorithm>

namespace DeimosForge::Sprites
{
    SpriteCollector::SpriteCollector(const Rendering::RenderPassResources& resources) : m_resources(resources.resources), m_statistics(resources.statistics), m_sources(SpriteSource::GetFactories().CreateAll(resources))
    {
    }

    void SpriteCollector::Collect(const Level::Level* level, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items)
    {
        if (!level)
        {
            return;
        }
        for (SpriteRenderer* renderer : level->FindComponentsOfType<SpriteRenderer>())
        {
            CollectSprite(*renderer, view, frustum, items);
        }
        for (const std::unique_ptr<SpriteSource>& source : m_sources)
        {
            source->Collect(*level, view, frustum, items);
        }
        std::ranges::sort(items, {}, &SpriteItem::order);
    }

    void SpriteCollector::CollectSprite(const SpriteRenderer& renderer, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items)
    {
        std::optional<SpriteQuad> quad = renderer.GetQuad();
        std::optional<SpriteMaterial> material = quad ? ResolveSpriteMaterial(m_resources, quad->sheet.get(), renderer.IsLit()) : std::nullopt;
        if (!material)
        {
            return;
        }
        const Math::Matrix4& world = renderer.GetTransform().GetWorldMatrix();
        if (!IsSpriteVisible(frustum, quad->GetBounds().Transformed(world)))
        {
            ++m_statistics.culledObjects;
            return;
        }
        ++m_statistics.visibleObjects;
        const Math::Vector3 corners[VerticesPerSprite] = {
            world.TransformPoint({ quad->minimum.x, quad->minimum.y, 0.0f }),
            world.TransformPoint({ quad->minimum.x, quad->maximum.y, 0.0f }),
            world.TransformPoint({ quad->maximum.x, quad->maximum.y, 0.0f }),
            world.TransformPoint({ quad->maximum.x, quad->minimum.y, 0.0f })
        };
        SpriteItem item;
        item.material = *material;
        WriteSpriteQuad(item.vertices, corners, quad->uvMinimum, quad->uvMaximum, renderer.GetColor());
        item.order = { SortingLayers::Get().GetOrder(renderer.GetSortingLayer()), renderer.GetOrderInLayer(), GetSpriteNearness(renderer.GetTransform().GetPosition(), view), renderer.GetOwner()->GetId().low, 0 };
        items.push_back(item);
    }
}
