#pragma once

#include "Rendering/RenderPass.h"
#include "Sprites/ProfileMarkers.h"
#include "Sprites/SpriteItem.h"

#include <memory>
#include <vector>

namespace DeimosForge::Sprites
{
    class SpritePass final : public Rendering::RenderPass
    {
    public:
        SpritePass(const Rendering::RenderPassResources& resources, const std::vector<SpriteItem>& items);

        Core::ProfileMarker GetMarker() const override { return ProfileMarkers::Sprites; }
        void Execute(Rendering::FrameContext& frame) override;

    private:
        RHI::Pipeline* GetSpritePipeline();
        void BindMaterial(RHI::CommandList& commands, const SpriteItem& item);
        void DrawSprites(RHI::CommandList& commands, uint32_t count);

        const std::vector<SpriteItem>& m_items;
        std::unique_ptr<RHI::Buffer> m_indices;
        std::vector<SpriteVertex> m_batch;
    };
}
