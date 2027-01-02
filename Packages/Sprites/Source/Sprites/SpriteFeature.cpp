#include "Sprites/SpriteFeature.h"

#include "Rendering/FrameContext.h"

namespace DeimosForge::Sprites
{
    SpriteFeature::SpriteFeature(const Rendering::RenderPassResources& resources) : m_collector(resources), m_pass(resources, m_items)
    {
    }

    void SpriteFeature::Collect(Rendering::FrameContext& frame, const Level::Level* level, const Math::Frustum& frustum)
    {
        m_items.clear();
        m_collector.Collect(level, frame.view, frustum, m_items);
    }

    void SpriteFeature::Draw(Rendering::FrameContext& frame)
    {
        m_pass.Execute(frame);
    }

    namespace
    {
        struct Registration
        {
            Registration()
            {
                Rendering::RenderFeature::GetFactories().Register<SpriteFeature>();
            }
        };

        Registration s_registration;
    }
}
