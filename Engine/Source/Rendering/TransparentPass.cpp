#include "Rendering/TransparentPass.h"

#include "Rendering/FrameContext.h"

namespace DeimosForge::Rendering
{
    void TransparentPass::Execute(FrameContext& frame)
    {
        if (frame.transparent.empty())
        {
            return;
        }
        RHI::CommandList& commands = frame.commands;
        RenderTargets& targets = frame.targets;
        RHI::RenderPassDesc pass;
        pass.colors.push_back({ targets.sceneColor.get(), 0, 0, RHI::LoadAction::Load });
        pass.depth.texture = targets.depth.get();
        pass.depth.load = RHI::LoadAction::Load;
        pass.debugName = "Transparent";
        commands.BeginRenderPass(pass);
        frame.lighting.Bind(commands, frame.viewConstants, m_resources);
        DrawItems(commands, frame.transparent, GetMeshPipelines(ShaderProgram::Forward, { SceneColorFormat }, DepthFormat, DepthWrite::Off, RHI::BlendState::Premultiplied()));
        commands.EndRenderPass();
    }
}
