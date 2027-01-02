#include "Platform/GamepadDevices.h"
#include "Platform/InputState.h"

#include <gtest/gtest.h>

#include <map>

using namespace DeimosForge::Platform;

namespace
{
    class GamepadDevicesTests : public ::testing::Test
    {
    protected:
        static GamepadReading Released()
        {
            GamepadReading reading;
            reading.axes[static_cast<size_t>(GamepadAxis::LeftTrigger)] = -1.0f;
            reading.axes[static_cast<size_t>(GamepadAxis::RightTrigger)] = -1.0f;
            return reading;
        }

        static GamepadReading Holding(GamepadButton button)
        {
            GamepadReading reading = Released();
            reading.buttons[static_cast<size_t>(button)] = true;
            return reading;
        }

        void SetAxis(int device, GamepadAxis axis, float value)
        {
            m_connected[device].axes[static_cast<size_t>(axis)] = value;
        }

        void Update()
        {
            m_devices.Update(m_input);
            m_input.BeginFrame();
        }

        std::map<int, GamepadReading> m_connected;
        InputState m_input;
        GamepadDevices m_devices{ [this](int device)
        {
            auto it = m_connected.find(device);
            return it == m_connected.end() ? std::nullopt : std::optional<GamepadReading>(it->second);
        } };
    };
}

TEST_F(GamepadDevicesTests, AGamepadKeepsItsPlace)
{
    m_connected[2] = Holding(GamepadButton::South);
    m_connected[5] = Holding(GamepadButton::East);
    Update();
    EXPECT_TRUE(m_input.IsGamepadButtonDown(0, GamepadButton::South));
    EXPECT_TRUE(m_input.IsGamepadButtonDown(1, GamepadButton::East));

    m_connected.erase(2);
    Update();
    EXPECT_FALSE(m_input.IsGamepadButtonDown(0, GamepadButton::South));
    EXPECT_TRUE(m_input.WasGamepadButtonReleased(0, GamepadButton::South));
    EXPECT_TRUE(m_input.IsGamepadButtonDown(1, GamepadButton::East));

    m_connected[7] = Holding(GamepadButton::North);
    Update();
    EXPECT_TRUE(m_input.IsGamepadButtonDown(0, GamepadButton::North));
    EXPECT_TRUE(m_input.IsGamepadButtonDown(1, GamepadButton::East));
}

TEST_F(GamepadDevicesTests, MoreGamepadsThanPlacesAreIgnored)
{
    for (int device = 0; device <= static_cast<int>(MaxGamepads); ++device)
    {
        m_connected[device] = Released();
    }
    m_connected[MaxGamepads] = Holding(GamepadButton::South);
    Update();
    for (size_t gamepad = 0; gamepad < MaxGamepads; ++gamepad)
    {
        EXPECT_FALSE(m_input.IsGamepadButtonDown(gamepad, GamepadButton::South));
    }
    m_connected.erase(1);
    Update();
    EXPECT_TRUE(m_input.IsGamepadButtonDown(1, GamepadButton::South));
}

TEST_F(GamepadDevicesTests, SticksHaveARoundDeadZoneAndUpIsPositive)
{
    m_connected[0] = Released();
    SetAxis(0, GamepadAxis::LeftX, 0.1f);
    SetAxis(0, GamepadAxis::LeftY, -0.1f);
    SetAxis(0, GamepadAxis::RightY, -1.0f);
    Update();
    EXPECT_EQ(m_input.GetGamepadAxis(0, GamepadAxis::LeftX), 0.0f);
    EXPECT_EQ(m_input.GetGamepadAxis(0, GamepadAxis::LeftY), 0.0f);
    EXPECT_FLOAT_EQ(m_input.GetGamepadAxis(0, GamepadAxis::RightY), 1.0f);

    SetAxis(0, GamepadAxis::LeftX, 0.14f);
    SetAxis(0, GamepadAxis::LeftY, 0.14f);
    Update();
    EXPECT_GT(m_input.GetGamepadAxis(0, GamepadAxis::LeftX), 0.0f);
    EXPECT_LT(m_input.GetGamepadAxis(0, GamepadAxis::LeftX), 0.1f);
    EXPECT_LT(m_input.GetGamepadAxis(0, GamepadAxis::LeftY), 0.0f);
}

TEST_F(GamepadDevicesTests, TriggersGoFromZeroToOne)
{
    m_connected[0] = Released();
    SetAxis(0, GamepadAxis::RightTrigger, 0.5f);
    Update();
    EXPECT_EQ(m_input.GetGamepadAxis(0, GamepadAxis::LeftTrigger), 0.0f);
    EXPECT_FALSE(m_input.IsGamepadButtonDown(0, GamepadButton::LeftTrigger));
    EXPECT_FLOAT_EQ(m_input.GetGamepadAxis(0, GamepadAxis::RightTrigger), 0.75f);
    EXPECT_TRUE(m_input.IsGamepadButtonDown(0, GamepadButton::RightTrigger));
}
