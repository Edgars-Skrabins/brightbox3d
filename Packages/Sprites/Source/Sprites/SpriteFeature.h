#pragma once

#include "Rendering/RenderFeature.h"
#include "Sprites/SpriteCollector.h"
#include "Sprites/SpritePass.h"

#include <vector>

namespace DeimosForge::Sprites
{
    class SpriteFeature final : public Rendering::RenderFeature
    {
    public:
        explicit SpriteFeature(const Rendering::RenderPassResources& resources);

        Core::ProfileMarker GetMarker() const override { return m_pass.GetMarker(); }
        void Collect(Rendering::FrameContext& frame, const Level::Level* level, const Math::Frustum& frustum) override;
        void Draw(Rendering::FrameContext& frame) override;

    private:
        std::vector<SpriteItem> m_items;
        SpriteCollector m_collector;
        SpritePass m_pass;
    };
}
