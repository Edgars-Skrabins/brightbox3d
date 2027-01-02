#include "Common/TestUtilities.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Platform/InputState.h"
#include "Runtime/InputScript.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using Core::EngineText;
using Platform::Key;
using Platform::MouseButton;
using Runtime::InputScript;

namespace
{
    Core::Result<InputScript> LoadScript(const std::string& json)
    {
        std::filesystem::path path = Tests::MakeTempDirectory("InputScript") / "input.json";
        EXPECT_TRUE(Core::FileSystem::WriteText(path, json));
        return InputScript::Load(path);
    }

    void ExpectInvalid(const std::string& json, size_t position, const std::string& reason)
    {
        Core::Result<InputScript> script = LoadScript(json);
        ASSERT_FALSE(script) << json;
        EXPECT_TRUE(script.GetError().GetText().ends_with(Core::Text(EngineText::InputEntryInvalid, position, reason))) << script.GetError().GetText();
    }
}

TEST(InputScriptTests, EventsReachTheInputOnTheirFrame)
{
    Core::Result<InputScript> script = LoadScript(R"([
        { "frame": 2, "key": "D", "down": true },
        { "frame": 2, "mouseButton": "Left", "down": true },
        { "frame": 2, "mousePosition": [640, 360] },
        { "frame": 2, "scroll": [0, 1.5] },
        { "frame": 2, "text": "aē" },
        { "frame": 2, "gamepad": 1, "button": "South", "down": true },
        { "frame": 2, "gamepad": 2, "axis": "LeftX", "value": -0.5 },
        { "frame": 4, "key": "D", "down": false }
    ])");
    ASSERT_TRUE(Tests::Succeeded(script));
    Platform::InputState input;
    auto advance = [&](int frame)
    {
        script->Apply(frame, input);
        input.BeginFrame();
    };

    advance(1);
    EXPECT_FALSE(input.IsKeyDown(Key::D));

    advance(2);
    EXPECT_TRUE(input.WasKeyPressed(Key::D));
    EXPECT_TRUE(input.WasMouseButtonPressed(MouseButton::Left));
    EXPECT_EQ(input.GetMousePosition().x, 640.0f);
    EXPECT_EQ(input.GetMousePosition().y, 360.0f);
    EXPECT_EQ(input.GetScrollDelta().y, 1.5f);
    EXPECT_EQ(input.GetTextInput(), U"a\u0113");
    EXPECT_TRUE(input.WasGamepadButtonPressed(0, Platform::GamepadButton::South));
    EXPECT_FLOAT_EQ(input.GetGamepadAxis(1, Platform::GamepadAxis::LeftX), -0.5f);

    advance(3);
    EXPECT_TRUE(input.IsKeyDown(Key::D));
    EXPECT_FALSE(input.WasKeyPressed(Key::D));
    EXPECT_TRUE(input.GetTextInput().empty());

    advance(4);
    EXPECT_FALSE(input.IsKeyDown(Key::D));
    EXPECT_TRUE(input.WasKeyReleased(Key::D));
}

TEST(InputScriptTests, ErrorsNameTheEntry)
{
    const std::string valid = R"({ "frame": 5, "key": "D", "down": true })";
    std::string noAction = Core::Text(EngineText::InputEntryWithoutAction);
    std::string outOfOrder = Core::Text(EngineText::InputFramesOutOfOrder);
    ExpectInvalid("[" + valid + R"(, { "frame": 6, "key": "Dee", "down": true }])", 2, Core::Text(EngineText::InputUnknownKey, "Dee"));
    ExpectInvalid(R"([{ "frame": 1, "mouseButton": "Lefty", "down": true }])", 1, Core::Text(EngineText::InputUnknownMouseButton, "Lefty"));
    ExpectInvalid(R"([{ "frame": 1, "gamepad": 1, "button": "A", "down": true }])", 1, Core::Text(EngineText::InputUnknownGamepadButton, "A"));
    ExpectInvalid(R"([{ "frame": 1, "gamepad": 1, "axis": "X", "value": 1 }])", 1, Core::Text(EngineText::InputUnknownGamepadAxis, "X"));
    ExpectInvalid(R"([{ "frame": 1, "gamepad": 5, "button": "South", "down": true }])", 1, Core::Text(EngineText::InputUnknownGamepad, Platform::MaxGamepads));
    ExpectInvalid(R"([{ "frame": 1, "gamepad": 1, "button": "South", "value": 1 }])", 1, noAction);
    ExpectInvalid("[" + valid + R"(, { "frame": 6 }])", 2, noAction);
    ExpectInvalid(R"([{ "frame": 1, "key": "D" }])", 1, noAction);
    ExpectInvalid(R"([{ "frame": 1, "scroll": [0, 1], "text": "a" }])", 1, noAction);
    ExpectInvalid("[" + valid + R"(, { "frame": 4, "text": "a" }])", 2, outOfOrder);
    ExpectInvalid(R"([{ "frame": 0, "text": "a" }])", 1, outOfOrder);
    EXPECT_FALSE(LoadScript(R"({ "frame": 1 })"));
}
