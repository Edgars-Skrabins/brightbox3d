#include "Common/TestUtilities.h"
#include "Framework/Camera.h"
#include "Level/Level.h"
#include "Rendering/RenderFeature.h"

#include <gtest/gtest.h>

using namespace DeimosForge;

namespace
{
    constexpr uint32_t ViewSize = 64;

    struct FeatureCalls
    {
        int collected = 0;
        int drawn = 0;
        const Level::Level* level = nullptr;
    };

    FeatureCalls s_calls;

    class CountingFeature final : public Rendering::RenderFeature
    {
    public:
        explicit CountingFeature(const Rendering::RenderPassResources& resources) {}

        Core::ProfileMarker GetMarker() const override { return { "Counting" }; }
        void Collect(Rendering::FrameContext& frame, const Level::Level* level, const Math::Frustum& frustum) override
        {
            EXPECT_EQ(s_calls.collected, s_calls.drawn);
            ++s_calls.collected;
            s_calls.level = level;
        }

        void Draw(Rendering::FrameContext& frame) override
        {
            ++s_calls.drawn;
            EXPECT_EQ(s_calls.collected, s_calls.drawn);
        }
    };
}

TEST(RenderFeatureTests, RegisteredFeaturesAreCollectedAndDrawnOncePerView)
{
    Rendering::RenderFeature::GetFactories().Register<CountingFeature>();
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RHI::TextureDesc desc;
    desc.width = ViewSize;
    desc.height = ViewSize;
    desc.format = RHI::Format::RGBA8Unorm;
    desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
    std::unique_ptr<RHI::Texture> output = context->GetDevice().CreateTexture(desc);
    Level::Level level;
    Framework::Camera* camera = *level.CreateObject<Framework::Camera>();
    s_calls = {};
    RHI::CommandList& commands = context->GetDevice().BeginFrame();
    for (uint64_t view = 1; view <= 2; ++view)
    {
        context->GetRenderer().Render(commands, &level, camera->BuildRenderView(ViewSize, ViewSize, view), output.get());
        EXPECT_EQ(s_calls.collected, static_cast<int>(view));
        EXPECT_EQ(s_calls.drawn, static_cast<int>(view));
    }
    context->GetDevice().EndFrame({});
    EXPECT_EQ(s_calls.level, &level);
}
