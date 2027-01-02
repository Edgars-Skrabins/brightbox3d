#pragma once

#include "Rendering/RenderPass.h"
#include "Rendering/SpriteItem.h"

#include <memory>
#include <vector>

namespace DeimosForge::Rendering
{
    class SpritePass final : public RenderPass
    {
    public:
        SpritePass(const RenderPassResources& resources, const std::vector<SpriteItem>& items);

        void Execute(FrameContext& frame) override;

    private:
        RHI::Pipeline* GetSpritePipeline();
        void BindMaterial(RHI::CommandList& commands, const SpriteItem& item);
        void DrawSprites(RHI::CommandList& commands, uint32_t count);

        const std::vector<SpriteItem>& m_items;
        std::unique_ptr<RHI::Buffer> m_indices;
        std::vector<SpriteVertex> m_batch;
    };
}
