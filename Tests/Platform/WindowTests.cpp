#include "Platform/Window.h"

#include <gtest/gtest.h>

using namespace DeimosForge::Platform;

namespace
{
    WindowDesc HiddenWindow()
    {
        WindowDesc desc;
        desc.visible = false;
        return desc;
    }
}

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
    Window window(HiddenWindow());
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
    Window window(HiddenWindow());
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
