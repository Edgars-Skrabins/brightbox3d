#include "Platform/InputState.h"

#include "Math/MathUtils.h"

#include <optional>

namespace DeimosForge::Platform
{
    namespace
    {
        constexpr float TriggerPressPoint = 0.5f;

        bool ValidKey(Key key)
        {
            int index = static_cast<int>(key);
            return index >= 0 && index < KeyCount;
        }

        bool ValidButton(MouseButton button)
        {
            int index = static_cast<int>(button);
            return index >= 0 && index < MouseButtonCount;
        }

        std::optional<GamepadAxis> TriggerAxis(GamepadButton button)
        {
            switch (button)
            {
            case GamepadButton::LeftTrigger:
                return GamepadAxis::LeftTrigger;
            case GamepadButton::RightTrigger:
                return GamepadAxis::RightTrigger;
            default:
                return std::nullopt;
            }
        }
    }

    template <size_t Count>
    void ButtonStates<Count>::BeginFrame()
    {
        m_down = m_live;
        m_pressed = m_pendingPressed;
        m_released = m_pendingReleased;
        m_pendingPressed.fill(false);
        m_pendingReleased.fill(false);
    }

    template <size_t Count>
    void ButtonStates<Count>::Set(size_t index, bool down)
    {
        if (m_live[index] != down)
        {
            m_live[index] = down;
            (down ? m_pendingPressed : m_pendingReleased)[index] = true;
        }
    }

    void InputState::BeginFrame()
    {
        m_keys.BeginFrame();
        m_buttons.BeginFrame();
        m_mouseDelta = m_hasMousePosition ? m_mousePosition - m_previousMousePosition : Math::Vector2();
        m_previousMousePosition = m_mousePosition;
        m_scrollDelta = m_pendingScroll;
        m_pendingScroll = {};
        m_text.swap(m_pendingText);
        m_pendingText.clear();
        for (GamepadState& gamepad : m_gamepads)
        {
            gamepad.buttons.BeginFrame();
            gamepad.axes = gamepad.liveAxes;
        }
    }

    void InputState::Reset()
    {
        m_keys = {};
        m_buttons = {};
        m_gamepads = {};
        m_mouseDelta = {};
        m_scrollDelta = {};
        m_pendingScroll = {};
        m_text.clear();
        m_pendingText.clear();
    }

    void InputState::SetKey(Key key, bool down)
    {
        if (ValidKey(key))
        {
            m_keys.Set(static_cast<size_t>(key), down);
        }
    }

    void InputState::SetMouseButton(MouseButton button, bool down)
    {
        if (ValidButton(button))
        {
            m_buttons.Set(static_cast<size_t>(button), down);
        }
    }

    void InputState::SetMousePosition(const Math::Vector2& position)
    {
        if (!m_hasMousePosition)
        {
            m_previousMousePosition = position;
            m_hasMousePosition = true;
        }
        m_mousePosition = position;
    }

    void InputState::AddScroll(const Math::Vector2& scroll)
    {
        m_pendingScroll += scroll;
    }

    void InputState::AddText(uint32_t codepoint)
    {
        m_pendingText.push_back(static_cast<char32_t>(codepoint));
    }

    bool InputState::IsKeyDown(Key key) const
    {
        return ValidKey(key) && m_keys.IsDown(static_cast<size_t>(key));
    }

    bool InputState::WasKeyPressed(Key key) const
    {
        return ValidKey(key) && m_keys.WasPressed(static_cast<size_t>(key));
    }

    bool InputState::WasKeyReleased(Key key) const
    {
        return ValidKey(key) && m_keys.WasReleased(static_cast<size_t>(key));
    }

    bool InputState::IsMouseButtonDown(MouseButton button) const
    {
        return ValidButton(button) && m_buttons.IsDown(static_cast<size_t>(button));
    }

    bool InputState::WasMouseButtonPressed(MouseButton button) const
    {
        return ValidButton(button) && m_buttons.WasPressed(static_cast<size_t>(button));
    }

    bool InputState::WasMouseButtonReleased(MouseButton button) const
    {
        return ValidButton(button) && m_buttons.WasReleased(static_cast<size_t>(button));
    }

    void InputState::SetGamepadButton(size_t gamepad, GamepadButton button, bool down)
    {
        if (std::optional<GamepadAxis> trigger = TriggerAxis(button))
        {
            SetGamepadAxis(gamepad, *trigger, down ? 1.0f : 0.0f);
        }
        else if (gamepad < m_gamepads.size())
        {
            m_gamepads[gamepad].buttons.Set(static_cast<size_t>(button), down);
        }
    }

    void InputState::SetGamepadAxis(size_t gamepad, GamepadAxis axis, float value)
    {
        if (gamepad >= m_gamepads.size())
        {
            return;
        }
        GamepadState& state = m_gamepads[gamepad];
        state.liveAxes[static_cast<size_t>(axis)] = Math::Clamp(value, -1.0f, 1.0f);
        for (GamepadButton button : { GamepadButton::LeftTrigger, GamepadButton::RightTrigger })
        {
            if (TriggerAxis(button) == axis)
            {
                state.buttons.Set(static_cast<size_t>(button), value >= TriggerPressPoint);
            }
        }
    }

    bool InputState::IsGamepadButtonDown(size_t gamepad, GamepadButton button) const
    {
        return gamepad < m_gamepads.size() && m_gamepads[gamepad].buttons.IsDown(static_cast<size_t>(button));
    }

    bool InputState::WasGamepadButtonPressed(size_t gamepad, GamepadButton button) const
    {
        return gamepad < m_gamepads.size() && m_gamepads[gamepad].buttons.WasPressed(static_cast<size_t>(button));
    }

    bool InputState::WasGamepadButtonReleased(size_t gamepad, GamepadButton button) const
    {
        return gamepad < m_gamepads.size() && m_gamepads[gamepad].buttons.WasReleased(static_cast<size_t>(button));
    }

    float InputState::GetGamepadAxis(size_t gamepad, GamepadAxis axis) const
    {
        return gamepad < m_gamepads.size() ? m_gamepads[gamepad].axes[static_cast<size_t>(axis)] : 0.0f;
    }
}
