#include "Rendering/SpriteFeature.h"

#include "Rendering/FrameContext.h"

namespace DeimosForge::Rendering
{
    SpriteFeature::SpriteFeature(const RenderPassResources& resources) : m_collector(resources), m_pass(resources, m_items)
    {
    }

    void SpriteFeature::Collect(FrameContext& frame, const Level::Level* level, const Math::Frustum& frustum)
    {
        m_items.clear();
        m_collector.Collect(level, frame.view, frustum, m_items);
    }

    void SpriteFeature::Draw(FrameContext& frame)
    {
        m_pass.Execute(frame);
    }

    namespace
    {
        struct Registration
        {
            Registration()
            {
                RenderFeature::GetFactories().Register<SpriteFeature>();
            }
        };

        Registration s_registration;
    }
}
