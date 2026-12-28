#include "Platform/InputState.h"

namespace BrightBox3D::Platform
{
    namespace
    {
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
    }

    void InputState::Reset()
    {
        m_keys = {};
        m_buttons = {};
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
}
