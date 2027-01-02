#include "Common/TestUtilities.h"
#include "Framework/Game.h"
#include "Framework/GameHost.h"
#include "Level/Level.h"
#include "RHI/Device.h"
#include "Runtime/WindowSetup.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using Framework::Game;
using Framework::GameHost;
using Framework::VSync;
using Framework::WindowChange;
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

TEST(WindowSetupTests, EveryRequestChangesOnlyWhatItAsksFor)
{
    WindowSettings settings{ .width = 640, .height = 400 };
    Platform::Window window(Runtime::WindowSetup::GetWindowDesc("Setup", settings));
    ASSERT_TRUE(window.IsValid());
    Math::Vector2 first = window.GetSize();
    RecordingSwapchain swapchain;
    GameHost host({ .window = settings });
    host.OnWindowSettingsChanged.Subscribe([&](const WindowSettings& now, WindowChange change) { Runtime::WindowSetup::ApplyChange(window, swapchain, now, change); });
    host.Start(std::make_unique<Level::Level>());

    Game::SetWindowSize(800, 500);
    EXPECT_FLOAT_EQ(window.GetSize().x / first.x, 800.0f / 640.0f);
    EXPECT_FLOAT_EQ(window.GetSize().y / first.y, 500.0f / 400.0f);
    Math::Vector2 requested = window.GetSize();

    window.SetSize({ 700.0f, 450.0f });
    Game::SetVSync(VSync::Off);
    EXPECT_FALSE(swapchain.hasVSync);
    EXPECT_EQ(Runtime::WindowSetup::GetPresentMode(Game::GetWindowSettings()), RHI::PresentMode::Immediate);
    Game::SetWindowMode(WindowMode::Fullscreen);
    EXPECT_FALSE(window.IsFullscreen()) << "a window in the background never goes fullscreen";
    EXPECT_EQ(window.GetSize().x, 700.0f) << "a size the player dragged stays when something else changes";

    Game::SetWindowSize(800, 500);
    EXPECT_EQ(window.GetSize().x, requested.x) << "asking for the last size again undoes the drag";
    EXPECT_EQ(window.GetSize().y, requested.y);
    host.Stop();
}
