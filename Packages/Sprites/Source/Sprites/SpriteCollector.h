#pragma once

#include "Sprites/SpriteSource.h"

#include <memory>
#include <vector>

namespace DeimosForge::Sprites
{
    class SpriteRenderer;

    class SpriteCollector
    {
    public:
        explicit SpriteCollector(const Rendering::RenderPassResources& resources);

        void Collect(const Level::Level* level, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);

    private:
        void CollectSprite(const SpriteRenderer& renderer, const Rendering::RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);

        Rendering::GpuResourceCache& m_resources;
        Rendering::RenderStatistics& m_statistics;
        std::vector<std::unique_ptr<SpriteSource>> m_sources;
    };
}
