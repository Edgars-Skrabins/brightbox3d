#pragma once

#include "Core/Result.h"
#include "Math/Vector2.h"
#include "Platform/Key.h"
#include "Serialization/Json.h"

#include <cstdint>
#include <filesystem>
#include <variant>
#include <vector>

namespace DeimosForge::Platform
{
    class InputState;
}

namespace DeimosForge::Runtime
{
    class InputScript
    {
    public:
        static Core::Result<InputScript> Load(const std::filesystem::path& path);

        void Apply(int frame, Platform::InputState& input) const;

    private:
        struct KeyChange
        {
            Platform::Key key;
            bool isDown;
        };

        struct MouseButtonChange
        {
            Platform::MouseButton button;
            bool isDown;
        };

        struct MouseMove
        {
            Math::Vector2 position;
        };

        struct Scroll
        {
            Math::Vector2 amount;
        };

        struct TextEntry
        {
            std::vector<uint32_t> codepoints;
        };

        struct GamepadButtonChange
        {
            size_t gamepad;
            Platform::GamepadButton button;
            bool isDown;
        };

        struct GamepadAxisChange
        {
            size_t gamepad;
            Platform::GamepadAxis axis;
            float value;
        };

        using Action = std::variant<KeyChange, MouseButtonChange, MouseMove, Scroll, TextEntry, GamepadButtonChange, GamepadAxisChange>;

        struct Event
        {
            int frame;
            Action action;
        };

        static Core::Result<InputScript> Read(const std::filesystem::path& path);
        static Core::Result<Action> ReadAction(const Serialization::JsonValue& entry);
        static Core::Result<Action> ReadGamepadAction(const Serialization::JsonValue& entry);
        static void Perform(const Action& action, Platform::InputState& input);

        std::vector<Event> m_events;
    };
}
