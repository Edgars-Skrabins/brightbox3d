#pragma once

#include "Rendering/SpriteSource.h"

#include <memory>
#include <vector>

namespace DeimosForge::Rendering
{
    class SpriteRenderer;

    class SpriteCollector
    {
    public:
        explicit SpriteCollector(const RenderPassResources& resources);

        void Collect(const Level::Level* level, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);

    private:
        void CollectSprite(const SpriteRenderer& renderer, const RenderView& view, const Math::Frustum& frustum, std::vector<SpriteItem>& items);

        GpuResourceCache& m_resources;
        RenderStatistics& m_statistics;
        std::vector<std::unique_ptr<SpriteSource>> m_sources;
    };
}
