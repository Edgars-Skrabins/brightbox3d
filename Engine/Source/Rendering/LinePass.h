#pragma once

#include "Rendering/DebugDraw.h"
#include "Rendering/ProfileMarkers.h"
#include "Rendering/RenderPass.h"

namespace DeimosForge::Rendering
{
    struct LineVertex;
    struct RenderView;

    class LinePass final : public RenderPass
    {
    public:
        using RenderPass::RenderPass;

        Core::ProfileMarker GetMarker() const override { return ProfileMarkers::Lines; }
        void Execute(FrameContext& frame) override;

    private:
        RHI::Pipeline* GetLinePipeline(RHI::Format format, DepthTest depthTest);
        void DrawLines(RHI::CommandList& commands, const std::vector<LineVertex>& lines, RHI::Format format, DepthTest depthTest, float gridFade);
    };
}
