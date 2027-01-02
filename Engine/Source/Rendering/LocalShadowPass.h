#pragma once

#include "Math/Matrix4.h"
#include "Rendering/LocalShadowSelection.h"
#include "Rendering/ProfileMarkers.h"
#include "Rendering/RenderPass.h"
#include "Rendering/ShadowAtlasAllocator.h"
#include "Rendering/ShadowViewContents.h"

#include <memory>
#include <vector>

namespace DeimosForge::Rendering
{
    class LocalShadowPass final : public RenderPass
    {
    public:
        using RenderPass::RenderPass;

        Core::ProfileMarker GetMarker() const override { return ProfileMarkers::LocalShadows; }
        void Execute(FrameContext& frame) override;

    private:
        struct PlannedLight
        {
            const LocalShadowCandidate* candidate = nullptr;
            std::vector<ShadowTile> tiles;
            uint32_t firstView = 0;
        };

        struct PlannedView
        {
            ShadowTile tile;
            Math::Matrix4 viewProjection;
            std::vector<const DrawItem*> casters;
        };

        void EnsureAtlas(uint32_t size);
        std::vector<PlannedLight> PlanLights(const FrameContext& frame, uint32_t atlasSize);
        PlannedView PlanView(const FrameContext& frame, const LocalShadowCandidate& candidate, const Math::Matrix4& viewProjection, const ShadowTile& tile) const;
        void RenderAtlas(FrameContext& frame, const std::vector<PlannedView>& views);
        void RenderTile(FrameContext& frame, const PlannedView& view, RHI::Pipeline* pipeline);

        std::unique_ptr<RHI::Texture> m_atlas;
        uint32_t m_atlasSize = 0;
        ShadowAtlasAllocator m_allocator;
        std::vector<ShadowViewContents> m_drawnViews;
    };
}
