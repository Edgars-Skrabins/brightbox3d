#include "Platform/GamepadDevices.h"

#include "Math/Vector2.h"
#include "Platform/InputState.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <utility>

namespace DeimosForge::Platform
{
    namespace
    {
        constexpr int DeviceCount = GLFW_JOYSTICK_LAST + 1;
        constexpr float StickDeadZone = 0.15f;

        constexpr std::pair<GamepadButton, int> DeviceButtons[] = {
            { GamepadButton::South, GLFW_GAMEPAD_BUTTON_A },
            { GamepadButton::East, GLFW_GAMEPAD_BUTTON_B },
            { GamepadButton::West, GLFW_GAMEPAD_BUTTON_X },
            { GamepadButton::North, GLFW_GAMEPAD_BUTTON_Y },
            { GamepadButton::LeftBumper, GLFW_GAMEPAD_BUTTON_LEFT_BUMPER },
            { GamepadButton::RightBumper, GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER },
            { GamepadButton::Back, GLFW_GAMEPAD_BUTTON_BACK },
            { GamepadButton::Start, GLFW_GAMEPAD_BUTTON_START },
            { GamepadButton::LeftStick, GLFW_GAMEPAD_BUTTON_LEFT_THUMB },
            { GamepadButton::RightStick, GLFW_GAMEPAD_BUTTON_RIGHT_THUMB },
            { GamepadButton::DpadUp, GLFW_GAMEPAD_BUTTON_DPAD_UP },
            { GamepadButton::DpadDown, GLFW_GAMEPAD_BUTTON_DPAD_DOWN },
            { GamepadButton::DpadLeft, GLFW_GAMEPAD_BUTTON_DPAD_LEFT },
            { GamepadButton::DpadRight, GLFW_GAMEPAD_BUTTON_DPAD_RIGHT }
        };

        float& Axis(GamepadReading& reading, GamepadAxis axis)
        {
            return reading.axes[static_cast<size_t>(axis)];
        }

        void ConvertStick(GamepadReading& reading, GamepadAxis horizontal, GamepadAxis vertical)
        {
            float& x = Axis(reading, horizontal);
            float& y = Axis(reading, vertical);
            float length = Math::Vector2(x, y).Length();
            float scale = length > StickDeadZone ? std::min((length - StickDeadZone) / (1.0f - StickDeadZone), 1.0f) / length : 0.0f;
            x *= scale;
            y *= -scale;
        }

        void ConvertTrigger(GamepadReading& reading, GamepadAxis trigger)
        {
            Axis(reading, trigger) = (Axis(reading, trigger) + 1.0f) * 0.5f;
        }

        void Store(const GamepadReading& values, InputState& input, size_t gamepad)
        {
            for (const auto& [button, deviceButton] : DeviceButtons)
            {
                input.SetGamepadButton(gamepad, button, values.buttons[static_cast<size_t>(button)]);
            }
            for (size_t axis = 0; axis < values.axes.size(); ++axis)
            {
                input.SetGamepadAxis(gamepad, static_cast<GamepadAxis>(axis), values.axes[axis]);
            }
        }
    }

    GamepadDevices::GamepadDevices(Reader reader) : m_reader(std::move(reader))
    {
    }

    std::optional<GamepadReading> GamepadDevices::ReadDevice(int device)
    {
        GLFWgamepadstate state;
        if (!glfwGetGamepadState(device, &state))
        {
            return std::nullopt;
        }
        GamepadReading reading;
        for (const auto& [button, deviceButton] : DeviceButtons)
        {
            reading.buttons[static_cast<size_t>(button)] = state.buttons[deviceButton] == GLFW_PRESS;
        }
        std::ranges::copy(state.axes, reading.axes.begin());
        return reading;
    }

    void GamepadDevices::Update(InputState& input)
    {
        for (int device = 0; device < DeviceCount; ++device)
        {
            std::optional<GamepadReading> reading = m_reader(device);
            auto place = std::ranges::find(m_devices, std::optional<int>(device));
            if (!reading)
            {
                if (place != m_devices.end())
                {
                    place->reset();
                    Store({}, input, static_cast<size_t>(place - m_devices.begin()));
                }
                continue;
            }
            if (place == m_devices.end())
            {
                place = std::ranges::find(m_devices, std::optional<int>());
            }
            if (place == m_devices.end())
            {
                continue;
            }
            *place = device;
            ConvertStick(*reading, GamepadAxis::LeftX, GamepadAxis::LeftY);
            ConvertStick(*reading, GamepadAxis::RightX, GamepadAxis::RightY);
            ConvertTrigger(*reading, GamepadAxis::LeftTrigger);
            ConvertTrigger(*reading, GamepadAxis::RightTrigger);
            Store(*reading, input, static_cast<size_t>(place - m_devices.begin()));
        }
    }
}
