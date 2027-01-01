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
