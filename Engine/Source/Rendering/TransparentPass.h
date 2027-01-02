#pragma once

#include "Rendering/ProfileMarkers.h"
#include "Rendering/RenderPass.h"

namespace DeimosForge::Rendering
{
    class TransparentPass final : public RenderPass
    {
    public:
        using RenderPass::RenderPass;

        Core::ProfileMarker GetMarker() const override { return ProfileMarkers::Transparent; }
        void Execute(FrameContext& frame) override;
    };
}
