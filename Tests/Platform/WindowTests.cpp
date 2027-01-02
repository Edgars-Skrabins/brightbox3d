#include "Platform/Window.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using namespace DeimosForge::Platform;

TEST(WindowTests, StaysHiddenInTheBackground)
{
    Window window(WindowDesc{});
    ASSERT_TRUE(window.IsValid());
    window.Show();
    window.Focus();
    Window::PollEvents();
    EXPECT_FALSE(window.IsVisible());
    EXPECT_FALSE(window.IsFocused());
}

TEST(WindowTests, LosingFocusReleasesKeysOfDevices)
{
    Window window(WindowDesc{});
    ASSERT_TRUE(window.IsValid());
    window.ReceiveKey({ .key = Key::W, .down = true });
    window.GetInput().BeginFrame();
    EXPECT_TRUE(window.GetInput().IsKeyDown(Key::W));
    window.ReceiveFocus(false);
    window.GetInput().BeginFrame();
    EXPECT_FALSE(window.GetInput().IsKeyDown(Key::W));
}

TEST(WindowTests, ScriptedInputIgnoresDevicesAndFocus)
{
    Window window(WindowDesc{});
    ASSERT_TRUE(window.IsValid());
    window.SetInputSource(InputSource::Script);
    int broadcasts = 0;
    window.OnKey.Subscribe([&](const KeyEvent&) { ++broadcasts; });
    window.GetInput().SetKey(Key::W, true);
    window.ReceiveKey({ .key = Key::S, .down = true });
    window.ReceiveMouseButton({ .button = MouseButton::Left, .down = true });
    window.ReceiveMouseMove({ 5.0f, 5.0f });
    window.ReceiveScroll({ 0.0f, 1.0f });
    window.ReceiveCharacter('a');
    window.ReceiveFocus(false);
    window.GetInput().BeginFrame();
    EXPECT_TRUE(window.GetInput().IsKeyDown(Key::W));
    EXPECT_FALSE(window.GetInput().IsKeyDown(Key::S));
    EXPECT_FALSE(window.GetInput().IsMouseButtonDown(MouseButton::Left));
    EXPECT_EQ(window.GetInput().GetMousePosition().x, 0.0f);
    EXPECT_EQ(window.GetInput().GetScrollDelta().y, 0.0f);
    EXPECT_TRUE(window.GetInput().GetTextInput().empty());
    EXPECT_EQ(broadcasts, 0);
}

TEST(WindowTests, LeavingFullscreenBringsBackPositionAndTheLastSizeSet)
{
#if defined(_WIN32)
    GTEST_SKIP() << "GLFW shows a hidden window that goes fullscreen";
#endif
    Window window(WindowDesc{});
    ASSERT_TRUE(window.IsValid());
    window.SetSize({ 640.0f, 400.0f });
    window.SetPosition({ 120.0f, 140.0f });
    Math::Vector2 size = window.GetSize();
    Math::Vector2 position = window.GetPosition();
    window.EnterFullscreen();
    window.EnterFullscreen();
    EXPECT_TRUE(window.IsFullscreen());
    EXPECT_FALSE(window.IsVisible());
    EXPECT_GT(window.GetSize().x, size.x);
    size = { 720.0f, 420.0f };
    window.SetSize(size);
    EXPECT_TRUE(window.IsFullscreen());
    EXPECT_GT(window.GetSize().x, size.x);
    window.LeaveFullscreen();
    EXPECT_FALSE(window.IsFullscreen());
    EXPECT_EQ(window.GetSize().x, size.x);
    EXPECT_EQ(window.GetSize().y, size.y);
    EXPECT_EQ(window.GetPosition().x, position.x);
    EXPECT_EQ(window.GetPosition().y, position.y);
}
