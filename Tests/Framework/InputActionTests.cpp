#include "Framework/InputAction.h"
#include "Framework/PlayerController.h"
#include "Level/Level.h"
#include "Platform/Input.h"
#include "Platform/Window.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace DeimosForge;
using Framework::AxisAction;
using Framework::ButtonAction;
using Platform::GamepadAxis;
using Platform::GamepadButton;
using Platform::Key;
using Platform::MouseButton;

namespace
{
    constexpr ButtonAction Jump{ Key::Space, MouseButton::Right, GamepadButton::South };
    constexpr AxisAction MoveX{ { Key::A, Key::D }, GamepadAxis::LeftX };
    constexpr AxisAction MoveY{ { Key::S, Key::W }, GamepadAxis::LeftY };

    static_assert(!std::is_constructible_v<ButtonAction, Key, Key, Key, Key, Key>);
    static_assert(!std::is_constructible_v<AxisAction, GamepadAxis, GamepadAxis, GamepadAxis, GamepadAxis, GamepadAxis>);

    class InputActionTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            ASSERT_TRUE(m_window.IsValid());
            Platform::Input::SetWindow(&m_window);
            m_first = m_level.CreateEngineObject<Framework::PlayerController>();
            m_second = m_level.CreateEngineObject<Framework::PlayerController>();
            Framework::PlayerController::StaticType().FindProperty("m_playerIndex")->GetValue<int32_t>(m_second) = 1;
        }

        void TearDown() override { Platform::Input::SetWindow(nullptr); }

        Platform::InputState& GetInput() { return m_window.GetInput(); }

        Platform::Window m_window{ Platform::WindowDesc{} };
        Level::Level m_level;
        Framework::PlayerController* m_first = nullptr;
        Framework::PlayerController* m_second = nullptr;
    };
}

TEST_F(InputActionTests, EveryKindOfButtonBindingWorks)
{
    auto expectOnePress = [&](const std::function<void(bool)>& set)
    {
        set(true);
        GetInput().BeginFrame();
        EXPECT_TRUE(m_first->IsDown(Jump));
        EXPECT_TRUE(m_first->WasPressed(Jump));
        GetInput().BeginFrame();
        EXPECT_TRUE(m_first->IsDown(Jump));
        EXPECT_FALSE(m_first->WasPressed(Jump));
        set(false);
        GetInput().BeginFrame();
        EXPECT_FALSE(m_first->IsDown(Jump));
        EXPECT_TRUE(m_first->WasReleased(Jump));
    };
    expectOnePress([&](bool down) { GetInput().SetKey(Key::Space, down); });
    expectOnePress([&](bool down) { GetInput().SetMouseButton(MouseButton::Right, down); });
    expectOnePress([&](bool down) { GetInput().SetGamepadButton(0, GamepadButton::South, down); });
}

TEST_F(InputActionTests, TheStrongestAxisBindingCounts)
{
    GetInput().SetGamepadAxis(0, GamepadAxis::LeftX, 0.25f);
    GetInput().BeginFrame();
    EXPECT_FLOAT_EQ(m_first->GetAxis(MoveX), 0.25f);
    GetInput().SetKey(Key::A, true);
    GetInput().BeginFrame();
    EXPECT_FLOAT_EQ(m_first->GetAxis(MoveX), -1.0f);
    GetInput().SetKey(Key::D, true);
    GetInput().BeginFrame();
    EXPECT_FLOAT_EQ(m_first->GetAxis(MoveX), 0.25f);
}

TEST_F(InputActionTests, AVectorIsNeverLongerThanOne)
{
    GetInput().SetKey(Key::D, true);
    GetInput().SetKey(Key::W, true);
    GetInput().BeginFrame();
    Math::Vector2 diagonal = m_first->GetVector(MoveX, MoveY);
    EXPECT_NEAR(diagonal.Length(), 1.0f, 1.0e-5f);
    EXPECT_FLOAT_EQ(diagonal.x, diagonal.y);
    GetInput().SetKey(Key::D, false);
    GetInput().SetKey(Key::W, false);
    GetInput().SetGamepadAxis(0, GamepadAxis::LeftY, 0.5f);
    GetInput().BeginFrame();
    EXPECT_FLOAT_EQ(m_first->GetVector(MoveX, MoveY).y, 0.5f);
}

TEST_F(InputActionTests, TheSecondPlayerOnlyHasTheSecondGamepad)
{
    GetInput().SetKey(Key::Space, true);
    GetInput().SetKey(Key::D, true);
    GetInput().SetMouseButton(MouseButton::Right, true);
    GetInput().SetGamepadButton(0, GamepadButton::South, true);
    GetInput().BeginFrame();
    EXPECT_FALSE(m_second->IsDown(Jump));
    EXPECT_EQ(m_second->GetAxis(MoveX), 0.0f);
    GetInput().SetGamepadButton(1, GamepadButton::South, true);
    GetInput().SetGamepadAxis(1, GamepadAxis::LeftX, -0.5f);
    GetInput().BeginFrame();
    EXPECT_TRUE(m_second->WasPressed(Jump));
    EXPECT_FLOAT_EQ(m_second->GetAxis(MoveX), -0.5f);
    EXPECT_FLOAT_EQ(m_first->GetAxis(MoveX), 1.0f);
}
