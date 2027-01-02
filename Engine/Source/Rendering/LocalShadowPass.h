#pragma once

#include "Math/Matrix4.h"
#include "Rendering/LocalShadowSelection.h"
#include "Rendering/ProfileMarkers.h"
#include "Rendering/RenderPass.h"
#include "Rendering/ShadowAtlasAllocator.h"
#include "Rendering/ShadowViewContents.h"

#include <memory>
#include <unordered_map>
#include <vector>

namespace DeimosForge::Rendering
{
    class LocalShadowPass final : public RenderPass
    {
    public:
        static constexpr uint32_t UnusedAtlasRenders = 120;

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

        struct Atlas
        {
            std::unique_ptr<RHI::Texture> texture;
            std::vector<ShadowViewContents> drawnViews;
            uint32_t rendersSinceUse = 0;
        };

        void ReleaseUnusedAtlases();
        Atlas& GetAtlas(uint32_t size);
        std::vector<PlannedLight> PlanLights(const FrameContext& frame, uint32_t atlasSize);
        PlannedView PlanView(const FrameContext& frame, const LocalShadowCandidate& candidate, const Math::Matrix4& viewProjection, const ShadowTile& tile) const;
        void RenderAtlas(FrameContext& frame, Atlas& atlas, const std::vector<PlannedView>& views);
        void RenderTile(FrameContext& frame, const PlannedView& view, RHI::Pipeline* pipeline);

        std::unordered_map<uint32_t, Atlas> m_atlases;
        ShadowAtlasAllocator m_allocator;
    };
}
