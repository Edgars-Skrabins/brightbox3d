#pragma once

#include "Platform/Key.h"

#include <array>
#include <functional>
#include <optional>

namespace DeimosForge::Platform
{
    class InputState;

    struct GamepadReading
    {
        std::array<bool, GamepadButtonCount> buttons{};
        std::array<float, GamepadAxisCount> axes{};
    };

    class GamepadDevices
    {
    public:
        using Reader = std::function<std::optional<GamepadReading>(int device)>;

        explicit GamepadDevices(Reader reader);

        void Update(InputState& input);

        static std::optional<GamepadReading> ReadDevice(int device);

    private:
        Reader m_reader;
        std::array<std::optional<int>, MaxGamepads> m_devices;
    };
}
