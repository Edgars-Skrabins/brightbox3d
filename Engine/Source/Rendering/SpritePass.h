#pragma once

#include "Rendering/RenderPass.h"
#include "Rendering/SpriteCollector.h"

#include <memory>
#include <vector>

namespace DeimosForge::Rendering
{
    class SpritePass final : public RenderPass
    {
    public:
        explicit SpritePass(const RenderPassResources& resources);

        void Execute(FrameContext& frame) override;

    private:
        RHI::Pipeline* GetSpritePipeline();
        void BindMaterial(RHI::CommandList& commands, const SpriteItem& item);
        void DrawSprites(RHI::CommandList& commands, uint32_t count);

        std::unique_ptr<RHI::Buffer> m_indices;
        std::vector<SpriteVertex> m_batch;
    };
}
