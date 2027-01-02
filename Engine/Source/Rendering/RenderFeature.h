#pragma once

#include "Core/FactoryList.h"
#include "Core/Profiler.h"
#include "Rendering/RenderPass.h"

namespace DeimosForge::Level
{
    class Level;
}

namespace DeimosForge::Math
{
    struct Frustum;
}

namespace DeimosForge::Rendering
{
    class RenderFeature
    {
    public:
        using Factories = Core::FactoryList<RenderFeature, const RenderPassResources&>;

        static Factories& GetFactories();

        virtual ~RenderFeature() = default;

        virtual Core::ProfileMarker GetMarker() const = 0;
        virtual void Collect(FrameContext& frame, const Level::Level* level, const Math::Frustum& frustum) = 0;
        virtual void Draw(FrameContext& frame) = 0;
    };
}
