#pragma once

#include "Rendering/RenderFeature.h"
#include "Rendering/SpriteCollector.h"
#include "Rendering/SpritePass.h"

#include <vector>

namespace DeimosForge::Rendering
{
    class SpriteFeature final : public RenderFeature
    {
    public:
        explicit SpriteFeature(const RenderPassResources& resources);

        void Collect(FrameContext& frame, const Level::Level* level, const Math::Frustum& frustum) override;
        void Draw(FrameContext& frame) override;

    private:
        std::vector<SpriteItem> m_items;
        SpriteCollector m_collector;
        SpritePass m_pass;
    };
}
