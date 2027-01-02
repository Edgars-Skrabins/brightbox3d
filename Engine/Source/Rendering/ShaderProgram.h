#pragma once

#include "RHI/Types.h"

#include <array>
#include <cstddef>
#include <vector>

namespace DeimosForge::Rendering
{
    enum class ShaderProgram
    {
        ShadowDepth,
        GBuffer,
        Forward,
        DeferredLighting,
        SSAO,
        SSAOBlur,
        TemporalResolve,
        BloomPrefilter,
        BloomDownsample,
        BloomUpsample,
        LogLuminance,
        ExposureAdapt,
        Tonemap,
        FXAA,
        SMAAEdge,
        SMAABlend,
        SMAANeighborhood,
        Lines,
        UI,
        ImGui,
        Sprite,
        Count
    };

    struct ShaderProgramInfo
    {
        const char* name;
        const char* file;
        const char* vertexEntry;
        const char* pixelEntry;
        const char* package = nullptr;
    };

    const ShaderProgramInfo& GetShaderProgramInfo(ShaderProgram program);

    struct PipelineKey
    {
        PipelineKey(ShaderProgram shaderProgram, const RHI::PipelineDesc& desc);

        ShaderProgram program;
        RHI::PrimitiveTopology topology;
        RHI::RasterizerState rasterizer;
        RHI::DepthStencilState depthStencil;
        std::array<RHI::BlendState, RHI::MaxColorTargets> blend;
        std::vector<RHI::Format> colorFormats;
        RHI::Format depthFormat;

        bool operator==(const PipelineKey& other) const = default;
    };

    struct PipelineKeyHash
    {
        size_t operator()(const PipelineKey& key) const;
    };
}
