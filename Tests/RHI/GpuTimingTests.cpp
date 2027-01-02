#include "Core/Profiler.h"
#include "RHI/Device.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace DeimosForge;
using namespace DeimosForge::RHI;

namespace
{
    constexpr uint32_t TargetSize = 1024;

    constexpr const char* CoveringShader = R"(
float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.5, 1.0);
}

float4 PSMain() : SV_Target0
{
    return float4(1.0, 0.5, 0.25, 1.0);
}
)";

    class GpuTimingTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_device = Device::Create();
            ASSERT_NE(m_device, nullptr);
            auto vertexShader = m_device->CreateShader({ CoveringShader, "VSMain", ShaderStage::Vertex, {}, "VS" });
            ASSERT_TRUE(vertexShader) << vertexShader.GetError().GetText();
            auto pixelShader = m_device->CreateShader({ CoveringShader, "PSMain", ShaderStage::Pixel, {}, "PS" });
            ASSERT_TRUE(pixelShader) << pixelShader.GetError().GetText();
            m_vertexShader = std::move(*vertexShader);
            m_pixelShader = std::move(*pixelShader);
            PipelineDesc pipeline;
            pipeline.vertexShader = m_vertexShader.get();
            pipeline.pixelShader = m_pixelShader.get();
            pipeline.rasterizer.cullMode = CullMode::None;
            pipeline.colorFormats = { Format::RGBA8Unorm };
            auto created = m_device->CreatePipeline(pipeline);
            ASSERT_TRUE(created) << created.GetError().GetText();
            m_pipeline = std::move(*created);
            m_target = CreateTarget(TargetSize);
        }

        std::unique_ptr<Texture> CreateTarget(uint32_t size) const
        {
            TextureDesc desc;
            desc.width = size;
            desc.height = size;
            desc.format = Format::RGBA8Unorm;
            desc.usage = TextureUsageRenderTarget;
            return m_device->CreateTexture(desc);
        }

        void DrawPass(CommandList& commands, const std::string& name) const
        {
            RenderPassDesc pass;
            pass.colors.push_back({ m_target.get(), 0, 0, LoadAction::Load, {} });
            pass.debugName = name;
            commands.BeginRenderPass(pass);
            commands.SetPipeline(m_pipeline.get());
            commands.Draw(3);
            commands.EndRenderPass();
        }

        template <typename Function>
        void DrawFrame(Function&& draw)
        {
            draw(m_device->BeginFrame());
            m_device->EndFrame({});
            m_device->WaitIdle();
            Core::Profiler::EndFrame();
        }

        static bool HasPass(const Core::ProfileFrame& frame, const std::string& name)
        {
            return std::ranges::find(frame.gpuPasses, name, &Core::ProfileGpuPass::name) != frame.gpuPasses.end();
        }

        std::unique_ptr<Device> m_device;
        std::unique_ptr<Shader> m_vertexShader;
        std::unique_ptr<Shader> m_pixelShader;
        std::unique_ptr<Pipeline> m_pipeline;
        std::unique_ptr<Texture> m_target;
        std::vector<Core::ProfileFrame> m_frames;
    };
}

TEST_F(GpuTimingTests, EveryPassHasItsTime)
{
    Core::ProfileRecorder recorder([this](const Core::ProfileFrame& frame) { m_frames.push_back(frame); });
    DrawFrame([&](CommandList& commands)
    {
        DrawPass(commands, "First");
        DrawPass(commands, "Second");
    });
    ASSERT_EQ(m_frames.size(), 1u);
    const Core::ProfileFrame& frame = m_frames[0];
    ASSERT_TRUE(frame.gpuMilliseconds);
    EXPECT_GT(*frame.gpuMilliseconds, 0.0);
    EXPECT_TRUE(HasPass(frame, "First"));
    EXPECT_TRUE(HasPass(frame, "Second"));
    for (const Core::ProfileGpuPass& pass : frame.gpuPasses)
    {
        EXPECT_GT(pass.milliseconds, 0.0);
        EXPECT_LE(pass.milliseconds, *frame.gpuMilliseconds * 1.5) << pass.name;
    }
}

TEST_F(GpuTimingTests, MorePassesThanCanBeTimedAreStillDrawn)
{
    constexpr int PassCount = 300;
    Core::ProfileRecorder recorder([this](const Core::ProfileFrame& frame) { m_frames.push_back(frame); });
    DrawFrame([&](CommandList& commands)
    {
        for (int pass = 0; pass < PassCount; ++pass)
        {
            DrawPass(commands, std::to_string(pass));
        }
    });
    ASSERT_EQ(m_frames.size(), 1u);
    EXPECT_TRUE(m_frames[0].gpuMilliseconds);
    EXPECT_TRUE(HasPass(m_frames[0], "0"));
}

TEST_F(GpuTimingTests, FramesBegunBeforeTheRecordingAreNotTimed)
{
    CommandList& commands = m_device->BeginFrame();
    Core::ProfileRecorder recorder([this](const Core::ProfileFrame& frame) { m_frames.push_back(frame); });
    DrawPass(commands, "Unrecorded");
    m_device->EndFrame({});
    m_device->WaitIdle();
    Core::Profiler::EndFrame();
    ASSERT_EQ(m_frames.size(), 1u);
    EXPECT_FALSE(m_frames[0].gpuMilliseconds);
    EXPECT_TRUE(m_frames[0].gpuPasses.empty());
}

TEST_F(GpuTimingTests, MemoryGrowsWithALargeTexture)
{
    constexpr uint32_t LargeSize = 4096;
    std::optional<uint64_t> before = m_device->GetMemoryUsage();
    ASSERT_TRUE(before);
    std::unique_ptr<Texture> large = CreateTarget(LargeSize);
    ASSERT_NE(large, nullptr);
    EXPECT_GE(*m_device->GetMemoryUsage(), *before + uint64_t{ LargeSize } * LargeSize * 4);
}
