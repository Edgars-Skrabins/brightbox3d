#pragma once

#include "Platform/Key.h"

#include <optional>
#include <string_view>

namespace DeimosForge::Platform
{
    std::string_view KeyName(Key key);
    std::string_view MouseButtonName(MouseButton button);
    std::string_view GamepadButtonName(GamepadButton button);
    std::string_view GamepadAxisName(GamepadAxis axis);
    std::optional<Key> FindKey(std::string_view name);
    std::optional<MouseButton> FindMouseButton(std::string_view name);
    std::optional<GamepadButton> FindGamepadButton(std::string_view name);
    std::optional<GamepadAxis> FindGamepadAxis(std::string_view name);
}
