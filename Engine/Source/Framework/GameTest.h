#pragma once

#include "Level/Categories.h"
#include "Math/Vector2.h"
#include "Platform/Key.h"
#include "Reflection/EngineObject.h"

#include <source_location>
#include <string>
#include <vector>

namespace DeimosForge::Framework
{
    struct GameTestFailure
    {
        std::string message;
        std::string file;
        int line = 0;
    };

    DeimosClass(.category = Categories::Gameplay, .icon = Icon::FlaskConical, .abstract = true)
    class GameTest : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        static constexpr float DefaultTimeLimit = 10.0f;

        virtual std::string GetLevelPath() const { return {}; }
        virtual float GetTimeLimit() const { return DefaultTimeLimit; }
        bool IsFinished() const { return m_isFinished; }
        const std::vector<GameTestFailure>& GetFailures() const { return m_failures; }

    protected:
        void Expect(bool condition, const std::string& message, std::source_location location = std::source_location::current());
        void Finish() { m_isFinished = true; }
        void Press(Platform::Key key);
        void Release(Platform::Key key);
        void Press(Platform::MouseButton button);
        void Release(Platform::MouseButton button);
        void Press(Platform::GamepadButton button, size_t gamepad = 0);
        void Release(Platform::GamepadButton button, size_t gamepad = 0);
        void SetAxis(Platform::GamepadAxis axis, float value, size_t gamepad = 0);
        void MoveMouse(const Math::Vector2& position);

    private:
        std::vector<GameTestFailure> m_failures;
        bool m_isFinished = false;
    };
}
