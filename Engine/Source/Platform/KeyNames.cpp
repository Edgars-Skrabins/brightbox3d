#include "Platform/KeyNames.h"

namespace DeimosForge::Platform
{
    namespace
    {
        template <typename Button, size_t Count>
        std::optional<Button> FindByName(std::string_view name, std::string_view (*nameOf)(Button))
        {
            for (size_t index = 0; index < Count && !name.empty(); ++index)
            {
                Button button = static_cast<Button>(index);
                if (nameOf(button) == name)
                {
                    return button;
                }
            }
            return std::nullopt;
        }
    }

    std::string_view KeyName(Key key)
    {
        switch (key)
        {
        case Key::Unknown:
            return {};
        case Key::Space:
            return "Space";
        case Key::Apostrophe:
            return "Apostrophe";
        case Key::Comma:
            return "Comma";
        case Key::Minus:
            return "Minus";
        case Key::Period:
            return "Period";
        case Key::Slash:
            return "Slash";
        case Key::Digit0:
            return "Digit0";
        case Key::Digit1:
            return "Digit1";
        case Key::Digit2:
            return "Digit2";
        case Key::Digit3:
            return "Digit3";
        case Key::Digit4:
            return "Digit4";
        case Key::Digit5:
            return "Digit5";
        case Key::Digit6:
            return "Digit6";
        case Key::Digit7:
            return "Digit7";
        case Key::Digit8:
            return "Digit8";
        case Key::Digit9:
            return "Digit9";
        case Key::Semicolon:
            return "Semicolon";
        case Key::Equal:
            return "Equal";
        case Key::A:
            return "A";
        case Key::B:
            return "B";
        case Key::C:
            return "C";
        case Key::D:
            return "D";
        case Key::E:
            return "E";
        case Key::F:
            return "F";
        case Key::G:
            return "G";
        case Key::H:
            return "H";
        case Key::I:
            return "I";
        case Key::J:
            return "J";
        case Key::K:
            return "K";
        case Key::L:
            return "L";
        case Key::M:
            return "M";
        case Key::N:
            return "N";
        case Key::O:
            return "O";
        case Key::P:
            return "P";
        case Key::Q:
            return "Q";
        case Key::R:
            return "R";
        case Key::S:
            return "S";
        case Key::T:
            return "T";
        case Key::U:
            return "U";
        case Key::V:
            return "V";
        case Key::W:
            return "W";
        case Key::X:
            return "X";
        case Key::Y:
            return "Y";
        case Key::Z:
            return "Z";
        case Key::LeftBracket:
            return "LeftBracket";
        case Key::Backslash:
            return "Backslash";
        case Key::RightBracket:
            return "RightBracket";
        case Key::GraveAccent:
            return "GraveAccent";
        case Key::Escape:
            return "Escape";
        case Key::Enter:
            return "Enter";
        case Key::Tab:
            return "Tab";
        case Key::Backspace:
            return "Backspace";
        case Key::Insert:
            return "Insert";
        case Key::Delete:
            return "Delete";
        case Key::Right:
            return "Right";
        case Key::Left:
            return "Left";
        case Key::Down:
            return "Down";
        case Key::Up:
            return "Up";
        case Key::PageUp:
            return "PageUp";
        case Key::PageDown:
            return "PageDown";
        case Key::Home:
            return "Home";
        case Key::End:
            return "End";
        case Key::CapsLock:
            return "CapsLock";
        case Key::ScrollLock:
            return "ScrollLock";
        case Key::NumLock:
            return "NumLock";
        case Key::PrintScreen:
            return "PrintScreen";
        case Key::Pause:
            return "Pause";
        case Key::F1:
            return "F1";
        case Key::F2:
            return "F2";
        case Key::F3:
            return "F3";
        case Key::F4:
            return "F4";
        case Key::F5:
            return "F5";
        case Key::F6:
            return "F6";
        case Key::F7:
            return "F7";
        case Key::F8:
            return "F8";
        case Key::F9:
            return "F9";
        case Key::F10:
            return "F10";
        case Key::F11:
            return "F11";
        case Key::F12:
            return "F12";
        case Key::Keypad0:
            return "Keypad0";
        case Key::Keypad1:
            return "Keypad1";
        case Key::Keypad2:
            return "Keypad2";
        case Key::Keypad3:
            return "Keypad3";
        case Key::Keypad4:
            return "Keypad4";
        case Key::Keypad5:
            return "Keypad5";
        case Key::Keypad6:
            return "Keypad6";
        case Key::Keypad7:
            return "Keypad7";
        case Key::Keypad8:
            return "Keypad8";
        case Key::Keypad9:
            return "Keypad9";
        case Key::KeypadDecimal:
            return "KeypadDecimal";
        case Key::KeypadDivide:
            return "KeypadDivide";
        case Key::KeypadMultiply:
            return "KeypadMultiply";
        case Key::KeypadSubtract:
            return "KeypadSubtract";
        case Key::KeypadAdd:
            return "KeypadAdd";
        case Key::KeypadEnter:
            return "KeypadEnter";
        case Key::KeypadEqual:
            return "KeypadEqual";
        case Key::LeftShift:
            return "LeftShift";
        case Key::LeftControl:
            return "LeftControl";
        case Key::LeftAlt:
            return "LeftAlt";
        case Key::LeftSuper:
            return "LeftSuper";
        case Key::RightShift:
            return "RightShift";
        case Key::RightControl:
            return "RightControl";
        case Key::RightAlt:
            return "RightAlt";
        case Key::RightSuper:
            return "RightSuper";
        case Key::Menu:
            return "Menu";
        }
        return {};
    }

    std::string_view MouseButtonName(MouseButton button)
    {
        switch (button)
        {
        case MouseButton::Left:
            return "Left";
        case MouseButton::Right:
            return "Right";
        case MouseButton::Middle:
            return "Middle";
        case MouseButton::Button4:
            return "Button4";
        case MouseButton::Button5:
            return "Button5";
        }
        return {};
    }

    std::string_view GamepadButtonName(GamepadButton button)
    {
        switch (button)
        {
        case GamepadButton::South:
            return "South";
        case GamepadButton::East:
            return "East";
        case GamepadButton::West:
            return "West";
        case GamepadButton::North:
            return "North";
        case GamepadButton::LeftBumper:
            return "LeftBumper";
        case GamepadButton::RightBumper:
            return "RightBumper";
        case GamepadButton::LeftTrigger:
            return "LeftTrigger";
        case GamepadButton::RightTrigger:
            return "RightTrigger";
        case GamepadButton::Back:
            return "Back";
        case GamepadButton::Start:
            return "Start";
        case GamepadButton::LeftStick:
            return "LeftStick";
        case GamepadButton::RightStick:
            return "RightStick";
        case GamepadButton::DpadUp:
            return "DpadUp";
        case GamepadButton::DpadDown:
            return "DpadDown";
        case GamepadButton::DpadLeft:
            return "DpadLeft";
        case GamepadButton::DpadRight:
            return "DpadRight";
        }
        return {};
    }

    std::string_view GamepadAxisName(GamepadAxis axis)
    {
        switch (axis)
        {
        case GamepadAxis::LeftX:
            return "LeftX";
        case GamepadAxis::LeftY:
            return "LeftY";
        case GamepadAxis::RightX:
            return "RightX";
        case GamepadAxis::RightY:
            return "RightY";
        case GamepadAxis::LeftTrigger:
            return "LeftTrigger";
        case GamepadAxis::RightTrigger:
            return "RightTrigger";
        }
        return {};
    }

    std::optional<Key> FindKey(std::string_view name)
    {
        return FindByName<Key, KeyCount>(name, &KeyName);
    }

    std::optional<MouseButton> FindMouseButton(std::string_view name)
    {
        return FindByName<MouseButton, MouseButtonCount>(name, &MouseButtonName);
    }

    std::optional<GamepadButton> FindGamepadButton(std::string_view name)
    {
        return FindByName<GamepadButton, GamepadButtonCount>(name, &GamepadButtonName);
    }

    std::optional<GamepadAxis> FindGamepadAxis(std::string_view name)
    {
        return FindByName<GamepadAxis, GamepadAxisCount>(name, &GamepadAxisName);
    }
}
