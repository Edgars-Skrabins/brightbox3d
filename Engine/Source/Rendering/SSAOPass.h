#pragma once

#include "Rendering/ProfileMarkers.h"
#include "Rendering/RenderConstants.h"
#include "Rendering/RenderPass.h"

namespace DeimosForge::Rendering
{
    class SSAOPass final : public RenderPass
    {
    public:
        explicit SSAOPass(const RenderPassResources& resources);

        Core::ProfileMarker GetMarker() const override { return ProfileMarkers::SSAO; }
        void Execute(FrameContext& frame) override;

    private:
        float m_kernel[SSAOKernelSize][4] = {};
    };
}
