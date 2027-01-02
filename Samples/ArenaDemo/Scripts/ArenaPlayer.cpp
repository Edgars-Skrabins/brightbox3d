#include "ArenaPlayer.h"

#include "Framework/PlayerController.h"

using DeimosForge::Framework::AxisAction;
using DeimosForge::Platform::GamepadAxis;
using DeimosForge::Platform::Key;

namespace
{
    constexpr AxisAction MoveX{ { Key::A, Key::D }, GamepadAxis::LeftX };
    constexpr AxisAction MoveZ{ { Key::S, Key::W }, GamepadAxis::LeftY };
    constexpr AxisAction LookX{ GamepadAxis::RightX };
    constexpr AxisAction LookY{ GamepadAxis::RightY };
}

void ArenaPlayer::OnGameStart()
{
    m_health = 100;
}

void ArenaPlayer::OnGameUpdate(float deltaTime)
{
    DeimosForge::Framework::PlayerController* controller = GetController();
    if (!controller)
    {
        return;
    }
    DeimosForge::Math::Vector2 mouse = controller->GetMouseDelta();
    controller->AddLookInput(mouse.x * m_lookSensitivity, mouse.y * m_lookSensitivity);
    DeimosForge::Math::Vector2 look = controller->GetVector(LookX, LookY) * m_gamepadLookSpeed * deltaTime;
    controller->AddLookInput(look.x, -look.y);
    DeimosForge::Math::Vector2 move = controller->GetVector(MoveX, MoveZ);
    GetTransform().SetRotation(DeimosForge::Math::Quaternion::Euler(0.0f, controller->GetYaw(), 0.0f));
    GetTransform().Translate(DeimosForge::Math::Vector3(move.x, 0.0f, move.y) * m_moveSpeed * deltaTime);
}
