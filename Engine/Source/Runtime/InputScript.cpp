#include "Runtime/InputScript.h"

#include "Core/EngineText.h"
#include "Core/Utf8.h"
#include "Platform/InputState.h"
#include "Platform/KeyNames.h"

#include <string>

namespace DeimosForge::Runtime
{
    namespace
    {
        constexpr const char* FrameKey = "frame";
        constexpr const char* KeyKey = "key";
        constexpr const char* MouseButtonKey = "mouseButton";
        constexpr const char* DownKey = "down";
        constexpr const char* MousePositionKey = "mousePosition";
        constexpr const char* ScrollKey = "scroll";
        constexpr const char* TextKey = "text";
        constexpr const char* GamepadKey = "gamepad";
        constexpr const char* ButtonKey = "button";
        constexpr const char* AxisKey = "axis";
        constexpr const char* ValueKey = "value";
        constexpr size_t ButtonEventMembers = 3;
        constexpr size_t ValueEventMembers = 2;
        constexpr size_t GamepadEventMembers = 4;
        constexpr int FirstFrame = 1;

        bool IsVector(const Serialization::JsonValue* value)
        {
            return value && value->IsArray() && value->Size() == 2 && (*value)[0].IsNumber() && (*value)[1].IsNumber();
        }

        Math::Vector2 ToVector(const Serialization::JsonValue& value)
        {
            return { value[0].GetFloat(), value[1].GetFloat() };
        }
    }

    Core::Result<InputScript> InputScript::Load(const std::filesystem::path& path)
    {
        Core::Result<InputScript> script = Read(path);
        if (!script)
        {
            return Core::Error(Core::EngineText::InputFileFailed, path.string(), script.GetError().GetText());
        }
        return script;
    }

    Core::Result<InputScript> InputScript::Read(const std::filesystem::path& path)
    {
        Serialization::JsonDocument document;
        if (Core::Result<void> loaded = Serialization::LoadJsonFile(path, document); !loaded)
        {
            return loaded.GetError();
        }
        if (!document.IsArray())
        {
            return Core::Error(Core::EngineText::InputFileNotAList);
        }
        InputScript script;
        int previousFrame = FirstFrame;
        for (const Serialization::JsonValue& entry : document.GetArray())
        {
            size_t position = script.m_events.size() + 1;
            const Serialization::JsonValue* frame = Serialization::FindMember(entry, FrameKey);
            if (!frame || !frame->IsInt() || frame->GetInt() < previousFrame)
            {
                return Core::Error(Core::EngineText::InputEntryInvalid, position, Core::Text(Core::EngineText::InputFramesOutOfOrder));
            }
            previousFrame = frame->GetInt();
            Core::Result<Action> action = ReadAction(entry);
            if (!action)
            {
                return Core::Error(Core::EngineText::InputEntryInvalid, position, action.GetError().GetText());
            }
            script.m_events.push_back({ previousFrame, std::move(*action) });
        }
        return script;
    }

    Core::Result<InputScript::Action> InputScript::ReadGamepadAction(const Serialization::JsonValue& entry)
    {
        const Serialization::JsonValue* number = Serialization::FindMember(entry, GamepadKey);
        if (!number->IsInt() || number->GetInt() < 1 || number->GetInt() > Platform::MaxGamepads)
        {
            return Core::Error(Core::EngineText::InputUnknownGamepad, Platform::MaxGamepads);
        }
        size_t gamepad = static_cast<size_t>(number->GetInt() - 1);
        const Serialization::JsonValue* down = Serialization::FindMember(entry, DownKey);
        if (Serialization::FindMember(entry, ButtonKey) && down && down->IsBool())
        {
            std::string name = Serialization::GetString(entry, ButtonKey);
            std::optional<Platform::GamepadButton> button = Platform::FindGamepadButton(name);
            if (!button)
            {
                return Core::Error(Core::EngineText::InputUnknownGamepadButton, name);
            }
            return Action(GamepadButtonChange{ gamepad, *button, down->GetBool() });
        }
        const Serialization::JsonValue* value = Serialization::FindMember(entry, ValueKey);
        if (Serialization::FindMember(entry, AxisKey) && value && value->IsNumber())
        {
            std::string name = Serialization::GetString(entry, AxisKey);
            std::optional<Platform::GamepadAxis> axis = Platform::FindGamepadAxis(name);
            if (!axis)
            {
                return Core::Error(Core::EngineText::InputUnknownGamepadAxis, name);
            }
            return Action(GamepadAxisChange{ gamepad, *axis, value->GetFloat() });
        }
        return Core::Error(Core::EngineText::InputEntryWithoutAction);
    }

    Core::Result<InputScript::Action> InputScript::ReadAction(const Serialization::JsonValue& entry)
    {
        if (Serialization::FindMember(entry, GamepadKey) && entry.MemberCount() == GamepadEventMembers)
        {
            return ReadGamepadAction(entry);
        }
        const Serialization::JsonValue* down = Serialization::FindMember(entry, DownKey);
        if (down && down->IsBool() && entry.MemberCount() == ButtonEventMembers)
        {
            if (Serialization::FindMember(entry, KeyKey))
            {
                std::string name = Serialization::GetString(entry, KeyKey);
                std::optional<Platform::Key> key = Platform::FindKey(name);
                if (!key)
                {
                    return Core::Error(Core::EngineText::InputUnknownKey, name);
                }
                return Action(KeyChange{ *key, down->GetBool() });
            }
            if (Serialization::FindMember(entry, MouseButtonKey))
            {
                std::string name = Serialization::GetString(entry, MouseButtonKey);
                std::optional<Platform::MouseButton> button = Platform::FindMouseButton(name);
                if (!button)
                {
                    return Core::Error(Core::EngineText::InputUnknownMouseButton, name);
                }
                return Action(MouseButtonChange{ *button, down->GetBool() });
            }
        }
        if (entry.MemberCount() == ValueEventMembers)
        {
            if (const Serialization::JsonValue* position = Serialization::FindMember(entry, MousePositionKey); IsVector(position))
            {
                return Action(MouseMove{ ToVector(*position) });
            }
            if (const Serialization::JsonValue* amount = Serialization::FindMember(entry, ScrollKey); IsVector(amount))
            {
                return Action(Scroll{ ToVector(*amount) });
            }
            if (const Serialization::JsonValue* text = Serialization::FindMember(entry, TextKey); text && text->IsString())
            {
                return Action(TextEntry{ Core::Utf8::Decode(text->GetString()) });
            }
        }
        return Core::Error(Core::EngineText::InputEntryWithoutAction);
    }

    void InputScript::Apply(int frame, Platform::InputState& input) const
    {
        for (const Event& event : m_events)
        {
            if (event.frame == frame)
            {
                Perform(event.action, input);
            }
        }
    }

    void InputScript::Perform(const Action& action, Platform::InputState& input)
    {
        if (const auto* key = std::get_if<KeyChange>(&action))
        {
            input.SetKey(key->key, key->isDown);
        }
        else if (const auto* button = std::get_if<MouseButtonChange>(&action))
        {
            input.SetMouseButton(button->button, button->isDown);
        }
        else if (const auto* move = std::get_if<MouseMove>(&action))
        {
            input.SetMousePosition(move->position);
        }
        else if (const auto* scroll = std::get_if<Scroll>(&action))
        {
            input.AddScroll(scroll->amount);
        }
        else if (const auto* text = std::get_if<TextEntry>(&action))
        {
            for (uint32_t codepoint : text->codepoints)
            {
                input.AddText(codepoint);
            }
        }
        else if (const auto* gamepadButton = std::get_if<GamepadButtonChange>(&action))
        {
            input.SetGamepadButton(gamepadButton->gamepad, gamepadButton->button, gamepadButton->isDown);
        }
        else if (const auto* gamepadAxis = std::get_if<GamepadAxisChange>(&action))
        {
            input.SetGamepadAxis(gamepadAxis->gamepad, gamepadAxis->axis, gamepadAxis->value);
        }
    }
}
