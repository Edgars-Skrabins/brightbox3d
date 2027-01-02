#pragma once

#include "Core/Profiler.h"
#include "Rendering/RenderStatistics.h"
#include "Rendering/ShaderProgram.h"
#include "RHI/Device.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace DeimosForge::Rendering
{
    class GpuResourceCache;
    class ShaderLibrary;
    struct DrawItem;
    struct FrameContext;

    constexpr uint32_t FullscreenTriangleVertices = 3;

    struct RenderPassResources
    {
        RHI::Device& device;
        ShaderLibrary& shaders;
        GpuResourceCache& resources;
        RenderStatistics& statistics;
    };

    enum class DepthWrite
    {
        On,
        Off
    };

    struct MeshPipelines
    {
        RHI::Pipeline* singleSided = nullptr;
        RHI::Pipeline* doubleSided = nullptr;
        RHI::Pipeline* mirroredSingleSided = nullptr;
        RHI::Pipeline* mirroredDoubleSided = nullptr;

        static MeshPipelines Uniform(RHI::Pipeline* pipeline) { return { pipeline, pipeline, pipeline, pipeline }; }
        RHI::Pipeline* Select(const DrawItem& item) const;
    };

    class RenderPass
    {
    public:
        explicit RenderPass(const RenderPassResources& resources);
        virtual ~RenderPass() = default;

        virtual Core::ProfileMarker GetMarker() const = 0;
        virtual void Execute(FrameContext& frame) = 0;

    protected:
        void DrawItems(RHI::CommandList& commands, const std::vector<const DrawItem*>& items, const MeshPipelines& pipelines);
        void FullscreenPass(RHI::CommandList& commands, RHI::Texture* target, RHI::Pipeline* pipeline, const char* name, RHI::LoadAction load, const std::function<void(RHI::CommandList&)>& bind);
        RHI::Pipeline* GetMeshPipeline(ShaderProgram program, const RHI::RasterizerState& rasterizer, const std::vector<RHI::Format>& colors, RHI::Format depth, DepthWrite depthWrite, const RHI::BlendState& blend);
        MeshPipelines GetMeshPipelines(ShaderProgram program, const std::vector<RHI::Format>& colors, RHI::Format depth, DepthWrite depthWrite, const RHI::BlendState& blend);
        RHI::Pipeline* GetFullscreenPipeline(ShaderProgram program, RHI::Format format, const RHI::BlendState& blend = {});

        RHI::Device& m_device;
        ShaderLibrary& m_shaders;
        GpuResourceCache& m_resources;
        RenderStatistics& m_statistics;
    };
}
