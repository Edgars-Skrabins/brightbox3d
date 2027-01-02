#include "Framework/GameTest.h"

#include "Platform/Input.h"
#include "Platform/Window.h"

#include <algorithm>

namespace DeimosForge::Framework
{
    void GameTest::Expect(bool condition, const std::string& message, std::source_location location)
    {
        int line = static_cast<int>(location.line());
        bool isKnown = std::ranges::any_of(m_failures, [&](const GameTestFailure& failure) { return failure.line == line && failure.message == message; });
        if (!condition && !isKnown)
        {
            m_failures.push_back({ message, location.file_name(), line });
        }
    }

    void GameTest::Press(Platform::Key key)
    {
        Platform::Input::GetWindow()->GetInput().SetKey(key, true);
    }

    void GameTest::Release(Platform::Key key)
    {
        Platform::Input::GetWindow()->GetInput().SetKey(key, false);
    }

    void GameTest::Press(Platform::MouseButton button)
    {
        Platform::Input::GetWindow()->GetInput().SetMouseButton(button, true);
    }

    void GameTest::Release(Platform::MouseButton button)
    {
        Platform::Input::GetWindow()->GetInput().SetMouseButton(button, false);
    }

    void GameTest::Press(Platform::GamepadButton button, size_t gamepad)
    {
        Platform::Input::GetWindow()->GetInput().SetGamepadButton(gamepad, button, true);
    }

    void GameTest::Release(Platform::GamepadButton button, size_t gamepad)
    {
        Platform::Input::GetWindow()->GetInput().SetGamepadButton(gamepad, button, false);
    }

    void GameTest::SetAxis(Platform::GamepadAxis axis, float value, size_t gamepad)
    {
        Platform::Input::GetWindow()->GetInput().SetGamepadAxis(gamepad, axis, value);
    }

    void GameTest::MoveMouse(const Math::Vector2& position)
    {
        Platform::Input::GetWindow()->GetInput().SetMousePosition(position);
    }
}
