#include "Rendering/ShaderProgram.h"

#include "Core/Hash.h"

#include <functional>
#include <iterator>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr const char* MeshVertex = "MeshVS";
        constexpr const char* FullscreenVertex = "FullscreenVS";

        constexpr ShaderProgramInfo Programs[] = {
            { "ShadowDepth", "GBuffer.hlsl", MeshVertex, "DepthOnlyPS" },
            { "GBuffer", "GBuffer.hlsl", MeshVertex, "GBufferPS" },
            { "Forward", "Forward.hlsl", MeshVertex, "ForwardPS" },
            { "DeferredLighting", "DeferredLighting.hlsl", FullscreenVertex, "DeferredLightingPS" },
            { "SSAO", "SSAO.hlsl", FullscreenVertex, "SSAOPS" },
            { "SSAOBlur", "SSAO.hlsl", FullscreenVertex, "SSAOBlurPS" },
            { "TemporalResolve", "PostProcess.hlsl", FullscreenVertex, "TemporalResolvePS" },
            { "BloomPrefilter", "PostProcess.hlsl", FullscreenVertex, "BloomPrefilterPS" },
            { "BloomDownsample", "PostProcess.hlsl", FullscreenVertex, "BloomDownsamplePS" },
            { "BloomUpsample", "PostProcess.hlsl", FullscreenVertex, "BloomUpsamplePS" },
            { "LogLuminance", "PostProcess.hlsl", FullscreenVertex, "LogLuminancePS" },
            { "ExposureAdapt", "PostProcess.hlsl", FullscreenVertex, "ExposureAdaptPS" },
            { "Tonemap", "Tonemap.hlsl", FullscreenVertex, "TonemapPS" },
            { "FXAA", "PostProcess.hlsl", FullscreenVertex, "FXAAPS" },
            { "SMAAEdge", "AntiAliasingSMAA.hlsl", "SMAAEdgeVS", "SMAAEdgePS" },
            { "SMAABlend", "AntiAliasingSMAA.hlsl", "SMAABlendVS", "SMAABlendPS" },
            { "SMAANeighborhood", "AntiAliasingSMAA.hlsl", "SMAANeighborhoodVS", "SMAANeighborhoodPS" },
            { "Lines", "Lines.hlsl", "LineVS", "LinePS" },
            { "UI", "UI.hlsl", "UIVS", "UIPS", "UI" },
            { "ImGui", "ImGui.hlsl", "ImGuiVS", "ImGuiPS" },
            { "Sprite", "Sprite.hlsl", "SpriteVS", "SpritePS", "Sprites" },
        };

        static_assert(std::size(Programs) == static_cast<size_t>(ShaderProgram::Count));
    }

    const ShaderProgramInfo& GetShaderProgramInfo(ShaderProgram program)
    {
        return Programs[static_cast<size_t>(program)];
    }

    PipelineKey::PipelineKey(ShaderProgram shaderProgram, const RHI::PipelineDesc& desc) : program(shaderProgram), topology(desc.topology), rasterizer(desc.rasterizer), depthStencil(desc.depthStencil), blend(desc.blend), colorFormats(desc.colorFormats), depthFormat(desc.depthFormat)
    {
    }

    size_t PipelineKeyHash::operator()(const PipelineKey& key) const
    {
        uint64_t hash = static_cast<uint64_t>(key.program);
        auto add = [&hash](auto... values) { ((hash = Core::HashCombine(hash, static_cast<uint64_t>(values))), ...); };
        const RHI::RasterizerState& rasterizer = key.rasterizer;
        add(key.topology, rasterizer.cullMode, rasterizer.wireframe, rasterizer.frontCounterClockwise, rasterizer.depthBias, rasterizer.depthClip, rasterizer.scissor);
        add(std::hash<float>()(rasterizer.slopeScaledDepthBias), std::hash<float>()(rasterizer.depthBiasClamp));
        add(key.depthStencil.depthTest, key.depthStencil.depthWrite, key.depthStencil.depthCompare, key.depthFormat);
        for (const RHI::BlendState& blend : key.blend)
        {
            add(blend.enabled, blend.sourceColor, blend.destinationColor, blend.colorOperation, blend.sourceAlpha, blend.destinationAlpha, blend.alphaOperation, blend.writeMask);
        }
        for (RHI::Format format : key.colorFormats)
        {
            add(format);
        }
        return static_cast<size_t>(hash);
    }
}
