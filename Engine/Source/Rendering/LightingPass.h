#pragma once

#include "Rendering/ProfileMarkers.h"
#include "Rendering/RenderPass.h"

namespace DeimosForge::Rendering
{
    class LightingPass final : public RenderPass
    {
    public:
        using RenderPass::RenderPass;

        Core::ProfileMarker GetMarker() const override { return ProfileMarkers::Lighting; }
        void Execute(FrameContext& frame) override;
    };
}
