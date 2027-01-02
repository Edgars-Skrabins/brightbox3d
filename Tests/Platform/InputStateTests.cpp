#include "Platform/InputState.h"

#include <gtest/gtest.h>

using namespace DeimosForge::Platform;

TEST(InputStateTests, HeldKeyIsPressedAndReleasedOnce)
{
    InputState input;
    input.SetKey(Key::Space, true);
    input.BeginFrame();
    EXPECT_TRUE(input.IsKeyDown(Key::Space));
    EXPECT_TRUE(input.WasKeyPressed(Key::Space));

    input.BeginFrame();
    EXPECT_TRUE(input.IsKeyDown(Key::Space));
    EXPECT_FALSE(input.WasKeyPressed(Key::Space));

    input.SetKey(Key::Space, false);
    input.BeginFrame();
    EXPECT_FALSE(input.IsKeyDown(Key::Space));
    EXPECT_TRUE(input.WasKeyReleased(Key::Space));

    input.BeginFrame();
    EXPECT_FALSE(input.WasKeyReleased(Key::Space));
}

TEST(InputStateTests, TapWithinOneFrameIsNotLost)
{
    InputState input;
    input.SetKey(Key::Space, true);
    input.SetKey(Key::Space, false);
    input.SetMouseButton(MouseButton::Left, true);
    input.SetMouseButton(MouseButton::Left, false);
    input.BeginFrame();
    EXPECT_FALSE(input.IsKeyDown(Key::Space));
    EXPECT_TRUE(input.WasKeyPressed(Key::Space));
    EXPECT_TRUE(input.WasKeyReleased(Key::Space));
    EXPECT_TRUE(input.WasMouseButtonPressed(MouseButton::Left));
    EXPECT_TRUE(input.WasMouseButtonReleased(MouseButton::Left));

    input.BeginFrame();
    EXPECT_FALSE(input.WasKeyPressed(Key::Space));
    EXPECT_FALSE(input.WasKeyReleased(Key::Space));
}

TEST(InputStateTests, HeldKeyPressedAgainWithinOneFrameStaysDown)
{
    InputState input;
    input.SetKey(Key::Space, true);
    input.BeginFrame();
    input.SetKey(Key::Space, false);
    input.SetKey(Key::Space, true);
    input.BeginFrame();
    EXPECT_TRUE(input.IsKeyDown(Key::Space));
    EXPECT_TRUE(input.WasKeyPressed(Key::Space));
    EXPECT_TRUE(input.WasKeyReleased(Key::Space));
}

TEST(InputStateTests, ResetForgetsEveryButton)
{
    InputState input;
    input.SetKey(Key::Space, true);
    input.BeginFrame();
    input.SetMouseButton(MouseButton::Left, true);
    input.Reset();
    input.BeginFrame();
    EXPECT_FALSE(input.IsKeyDown(Key::Space));
    EXPECT_FALSE(input.WasMouseButtonPressed(MouseButton::Left));
}

TEST(InputStateTests, GamepadButtonsArePressedAndReleasedOnce)
{
    InputState input;
    input.SetGamepadButton(1, GamepadButton::South, true);
    input.BeginFrame();
    EXPECT_TRUE(input.WasGamepadButtonPressed(1, GamepadButton::South));
    EXPECT_FALSE(input.IsGamepadButtonDown(0, GamepadButton::South));
    input.BeginFrame();
    EXPECT_TRUE(input.IsGamepadButtonDown(1, GamepadButton::South));
    EXPECT_FALSE(input.WasGamepadButtonPressed(1, GamepadButton::South));
    input.SetGamepadButton(1, GamepadButton::South, false);
    input.BeginFrame();
    EXPECT_TRUE(input.WasGamepadButtonReleased(1, GamepadButton::South));
    input.BeginFrame();
    EXPECT_FALSE(input.WasGamepadButtonReleased(1, GamepadButton::South));
}

TEST(InputStateTests, ATriggerIsAButtonFromHalfWay)
{
    InputState input;
    input.SetGamepadAxis(0, GamepadAxis::LeftTrigger, 0.4f);
    input.BeginFrame();
    EXPECT_FLOAT_EQ(input.GetGamepadAxis(0, GamepadAxis::LeftTrigger), 0.4f);
    EXPECT_FALSE(input.IsGamepadButtonDown(0, GamepadButton::LeftTrigger));
    input.SetGamepadAxis(0, GamepadAxis::LeftTrigger, 0.5f);
    input.BeginFrame();
    EXPECT_TRUE(input.WasGamepadButtonPressed(0, GamepadButton::LeftTrigger));
    input.SetGamepadButton(0, GamepadButton::RightTrigger, true);
    input.BeginFrame();
    EXPECT_TRUE(input.IsGamepadButtonDown(0, GamepadButton::RightTrigger));
    EXPECT_EQ(input.GetGamepadAxis(0, GamepadAxis::RightTrigger), 1.0f);
}

TEST(InputStateTests, ResetForgetsGamepads)
{
    InputState input;
    input.SetGamepadButton(0, GamepadButton::South, true);
    input.SetGamepadAxis(0, GamepadAxis::LeftX, 1.0f);
    input.Reset();
    input.BeginFrame();
    EXPECT_FALSE(input.IsGamepadButtonDown(0, GamepadButton::South));
    EXPECT_EQ(input.GetGamepadAxis(0, GamepadAxis::LeftX), 0.0f);
}
