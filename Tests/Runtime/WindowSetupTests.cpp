#include "Common/TestUtilities.h"
#include "RHI/Device.h"
#include "Runtime/WindowSetup.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using Framework::WindowMode;
using Framework::WindowSettings;

namespace
{
    class RecordingSwapchain : public RHI::Swapchain
    {
    public:
        RHI::Texture* AcquireNextTexture() override { return nullptr; }
        void Resize(uint32_t, uint32_t) override {}
        uint32_t GetWidth() const override { return 0; }
        uint32_t GetHeight() const override { return 0; }
        RHI::Format GetFormat() const override { return RHI::Format::BGRA8Unorm; }
        void SetVSync(bool enabled) override { hasVSync = enabled; }

        bool hasVSync = true;
    };
}

TEST(WindowSetupTests, SizeAndVSyncAreAppliedToAHiddenWindow)
{
    WindowSettings settings{ .width = 640, .height = 400 };
    Platform::Window window(Runtime::WindowSetup::GetWindowDesc("Setup", settings));
    ASSERT_TRUE(window.IsValid());
    Math::Vector2 first = window.GetSize();
    RecordingSwapchain swapchain;
    WindowSettings changed = settings;
    changed.width = 800;
    changed.height = 500;
    changed.vSync = false;
    changed.mode = WindowMode::Fullscreen;
    Runtime::WindowSetup::ApplyChange(window, swapchain, settings, changed);
    EXPECT_FLOAT_EQ(window.GetSize().x / first.x, 800.0f / 640.0f);
    EXPECT_FLOAT_EQ(window.GetSize().y / first.y, 500.0f / 400.0f);
    EXPECT_FALSE(swapchain.hasVSync);
    EXPECT_FALSE(window.IsFullscreen()) << "a window in the background never goes fullscreen";
    EXPECT_EQ(Runtime::WindowSetup::GetPresentMode(changed), RHI::PresentMode::Immediate);

    window.SetSize({ 700.0f, 450.0f });
    WindowSettings synced = changed;
    synced.vSync = true;
    Runtime::WindowSetup::ApplyChange(window, swapchain, changed, synced);
    EXPECT_TRUE(swapchain.hasVSync);
    EXPECT_EQ(window.GetSize().x, 700.0f) << "a size the player dragged stays when something else changes";
}
