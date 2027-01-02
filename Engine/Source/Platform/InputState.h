#pragma once

#include "Math/Vector2.h"
#include "Platform/Key.h"

#include <array>
#include <cstdint>
#include <string>

namespace DeimosForge::Platform
{
    template <size_t Count>
    class ButtonStates
    {
    public:
        void BeginFrame();
        void Set(size_t index, bool down);
        bool IsDown(size_t index) const { return m_down[index]; }
        bool WasPressed(size_t index) const { return m_pressed[index]; }
        bool WasReleased(size_t index) const { return m_released[index]; }

    private:
        std::array<bool, Count> m_live{};
        std::array<bool, Count> m_pendingPressed{};
        std::array<bool, Count> m_pendingReleased{};
        std::array<bool, Count> m_down{};
        std::array<bool, Count> m_pressed{};
        std::array<bool, Count> m_released{};
    };

    class InputState
    {
    public:
        void BeginFrame();
        void Reset();

        void SetKey(Key key, bool down);
        void SetMouseButton(MouseButton button, bool down);
        void SetMousePosition(const Math::Vector2& position);
        void AddScroll(const Math::Vector2& scroll);
        void AddText(uint32_t codepoint);
        void SetGamepadButton(size_t gamepad, GamepadButton button, bool down);
        void SetGamepadAxis(size_t gamepad, GamepadAxis axis, float value);

        bool IsKeyDown(Key key) const;
        bool WasKeyPressed(Key key) const;
        bool WasKeyReleased(Key key) const;
        bool IsMouseButtonDown(MouseButton button) const;
        bool WasMouseButtonPressed(MouseButton button) const;
        bool WasMouseButtonReleased(MouseButton button) const;
        Math::Vector2 GetMousePosition() const { return m_mousePosition; }
        Math::Vector2 GetMouseDelta() const { return m_mouseDelta; }
        Math::Vector2 GetScrollDelta() const { return m_scrollDelta; }
        const std::u32string& GetTextInput() const { return m_text; }
        bool IsGamepadButtonDown(size_t gamepad, GamepadButton button) const;
        bool WasGamepadButtonPressed(size_t gamepad, GamepadButton button) const;
        bool WasGamepadButtonReleased(size_t gamepad, GamepadButton button) const;
        float GetGamepadAxis(size_t gamepad, GamepadAxis axis) const;

    private:
        struct GamepadState
        {
            ButtonStates<GamepadButtonCount> buttons;
            std::array<float, GamepadAxisCount> liveAxes{};
            std::array<float, GamepadAxisCount> axes{};
        };

        ButtonStates<KeyCount> m_keys;
        ButtonStates<MouseButtonCount> m_buttons;
        std::array<GamepadState, MaxGamepads> m_gamepads;
        Math::Vector2 m_mousePosition;
        Math::Vector2 m_previousMousePosition;
        Math::Vector2 m_mouseDelta;
        Math::Vector2 m_pendingScroll;
        Math::Vector2 m_scrollDelta;
        std::u32string m_pendingText;
        std::u32string m_text;
        bool m_hasMousePosition = false;
    };
}
