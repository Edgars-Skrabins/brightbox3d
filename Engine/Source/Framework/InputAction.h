#pragma once

#include "Platform/Key.h"

#include <array>
#include <variant>

namespace DeimosForge::Framework
{
    inline constexpr size_t MaxActionBindings = 4;

    using ButtonBinding = std::variant<std::monostate, Platform::Key, Platform::MouseButton, Platform::GamepadButton>;

    struct KeyPair
    {
        Platform::Key negative;
        Platform::Key positive;
    };

    struct AxisBinding
    {
        constexpr AxisBinding() = default;
        constexpr AxisBinding(Platform::Key negative, Platform::Key positive) : source(KeyPair{ negative, positive }) {}
        constexpr AxisBinding(Platform::GamepadAxis axis) : source(axis) {}

        std::variant<std::monostate, KeyPair, Platform::GamepadAxis> source;
    };

    struct ButtonAction
    {
        constexpr ButtonAction(ButtonBinding first, ButtonBinding second = {}, ButtonBinding third = {}, ButtonBinding fourth = {}) : bindings{ first, second, third, fourth } {}

        std::array<ButtonBinding, MaxActionBindings> bindings;
    };

    struct AxisAction
    {
        constexpr AxisAction(AxisBinding first, AxisBinding second = {}, AxisBinding third = {}, AxisBinding fourth = {}) : bindings{ first, second, third, fourth } {}

        std::array<AxisBinding, MaxActionBindings> bindings;
    };
}
