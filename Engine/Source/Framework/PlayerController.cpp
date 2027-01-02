#include "Framework/PlayerController.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Framework/Camera.h"
#include "Framework/GameModeBase.h"
#include "Framework/PlayableLevelObject.h"
#include "Level/Level.h"
#include "Platform/Input.h"
#include "Reflection/GameCall.h"

#include <algorithm>
#include <cmath>

namespace DeimosForge::Framework
{
    using Reflection::GameCall;
    using Reflection::GameCallback;

    namespace
    {
        constexpr float MaxLookPitch = 89.0f;
        constexpr int32_t ViewTargetPriority = 100;
        constexpr int32_t KeyboardPlayer = 0;

        struct ButtonQuery
        {
            bool (*key)(Platform::Key);
            bool (*mouseButton)(Platform::MouseButton);
            bool (*gamepadButton)(size_t, Platform::GamepadButton);
        };

        bool Matches(const ButtonBinding& binding, int32_t player, const ButtonQuery& query)
        {
            if (const auto* button = std::get_if<Platform::GamepadButton>(&binding))
            {
                return query.gamepadButton(static_cast<size_t>(player), *button);
            }
            if (player != KeyboardPlayer)
            {
                return false;
            }
            if (const auto* key = std::get_if<Platform::Key>(&binding))
            {
                return query.key(*key);
            }
            const auto* mouseButton = std::get_if<Platform::MouseButton>(&binding);
            return mouseButton && query.mouseButton(*mouseButton);
        }

        bool AnyMatches(const ButtonAction& action, int32_t player, const ButtonQuery& query)
        {
            return std::ranges::any_of(action.bindings, [&](const ButtonBinding& binding) { return Matches(binding, player, query); });
        }

        float ReadAxis(const AxisBinding& binding, int32_t player)
        {
            if (const auto* axis = std::get_if<Platform::GamepadAxis>(&binding.source))
            {
                return Platform::Input::GetGamepadAxis(static_cast<size_t>(player), *axis);
            }
            const auto* keys = std::get_if<KeyPair>(&binding.source);
            return keys && player == KeyboardPlayer ? Platform::Input::GetAxis(keys->negative, keys->positive) : 0.0f;
        }
    }

    void PlayerController::OnGameStart()
    {
        if (m_lockCursorOnStart)
        {
            SetCursorLocked(true);
        }
    }

    void PlayerController::OnGameUpdateLate(float deltaTime)
    {
        Camera* viewTarget = GetViewTarget();
        if (viewTarget && m_cameraUsesLookRotation)
        {
            viewTarget->GetTransform().SetRotation(Math::Quaternion::Euler(m_pitch, m_yaw, 0.0f));
        }
    }

    void PlayerController::OnDestroy()
    {
        UnPossess();
        if (Platform::Input::IsCursorLocked())
        {
            SetCursorLocked(false);
        }
    }

    void PlayerController::CarryReferences(Reflection::ReferenceCarrier& carrier)
    {
        carrier.Carry(m_playable);
        Camera* viewTarget = GetViewTarget();
        carrier.Carry(viewTarget);
        m_viewTarget = viewTarget;
    }

    void PlayerController::Possess(PlayableLevelObject& playable)
    {
        if (m_playable == &playable)
        {
            return;
        }
        if (PlayerController* previous = playable.GetController())
        {
            previous->UnPossess();
        }
        UnPossess();
        m_playable = &playable;
        playable.m_controller = this;
        m_yaw = playable.GetTransform().GetEulerAngles().y;
        m_pitch = 0.0f;
        Camera* camera = playable.FindCamera();
        if (!camera && m_spawnCamera)
        {
            camera = CreateViewCamera(playable);
        }
        if (camera)
        {
            SetViewTarget(camera);
        }
        GameCall::Invoke(playable, GameCallback::Possessed, [&] { playable.OnPossessed(*this); });
    }

    void PlayerController::UnPossess()
    {
        PlayableLevelObject* playable = m_playable;
        if (!playable)
        {
            return;
        }
        m_playable = nullptr;
        playable->m_controller = nullptr;
        GameCall::Invoke(*playable, GameCallback::Unpossessed, [&] { playable->OnUnpossessed(); });
    }

    void PlayerController::SetViewTarget(Camera* camera)
    {
        Camera* previous = GetViewTarget();
        if (camera == previous)
        {
            return;
        }
        if (previous)
        {
            previous->SetPriority(m_viewTargetPriority);
        }
        m_viewTarget = camera;
        if (camera)
        {
            m_viewTargetPriority = camera->GetPriority();
            camera->SetPriority(std::max(m_viewTargetPriority, ViewTargetPriority - m_playerIndex));
        }
    }

    Camera* PlayerController::GetViewTarget() const
    {
        return m_viewTarget.Get(GetLevel());
    }

    Camera* PlayerController::CreateViewCamera(PlayableLevelObject& playable)
    {
        Level::Level* level = playable.GetLevel();
        if (!level)
        {
            return nullptr;
        }
        Core::Result<Camera*> created = level->CreateObject<Camera>(playable.GetCollection(), &playable);
        if (!created)
        {
            Core::Log::Error(created.GetError().GetText());
            return nullptr;
        }
        Camera* camera = *created;
        camera->SetName(Core::Text(Core::EngineText::CameraName, playable.GetName()));
        camera->SetOwnerId(playable.GetId());
        camera->GetTransform().SetLocalPosition(m_cameraOffset);
        return camera;
    }

    void PlayerController::HandlePlayableDestroyed()
    {
        UnPossess();
        if (Level::Level* level = GetLevel(); level && !level->IsEnding())
        {
            if (GameModeBase* gameMode = GameModeBase::Get(*level))
            {
                GameCall::Invoke(*gameMode, GameCallback::PlayableDestroyed, [&] { gameMode->OnPlayableDestroyed(*this); });
            }
        }
    }

    bool PlayerController::IsDown(const ButtonAction& action) const
    {
        return AnyMatches(action, m_playerIndex, { &Platform::Input::IsKeyDown, &Platform::Input::IsMouseButtonDown, &Platform::Input::IsGamepadButtonDown });
    }

    bool PlayerController::WasPressed(const ButtonAction& action) const
    {
        return AnyMatches(action, m_playerIndex, { &Platform::Input::WasKeyPressed, &Platform::Input::WasMouseButtonPressed, &Platform::Input::WasGamepadButtonPressed });
    }

    bool PlayerController::WasReleased(const ButtonAction& action) const
    {
        return AnyMatches(action, m_playerIndex, { &Platform::Input::WasKeyReleased, &Platform::Input::WasMouseButtonReleased, &Platform::Input::WasGamepadButtonReleased });
    }

    float PlayerController::GetAxis(const AxisAction& action) const
    {
        float strongest = 0.0f;
        for (const AxisBinding& binding : action.bindings)
        {
            float value = ReadAxis(binding, m_playerIndex);
            if (std::abs(value) > std::abs(strongest))
            {
                strongest = value;
            }
        }
        return strongest;
    }

    Math::Vector2 PlayerController::GetVector(const AxisAction& x, const AxisAction& y) const
    {
        Math::Vector2 vector(GetAxis(x), GetAxis(y));
        return vector.LengthSquared() > 1.0f ? vector.Normalized() : vector;
    }

    bool PlayerController::IsKeyDown(Platform::Key key) const
    {
        return m_playerIndex == 0 && Platform::Input::IsKeyDown(key);
    }

    bool PlayerController::WasKeyPressed(Platform::Key key) const
    {
        return m_playerIndex == 0 && Platform::Input::WasKeyPressed(key);
    }

    Math::Vector2 PlayerController::GetMouseDelta() const
    {
        return m_playerIndex == 0 ? Platform::Input::GetMouseDelta() : Math::Vector2();
    }

    void PlayerController::SetCursorLocked(bool locked)
    {
        if (m_playerIndex == 0)
        {
            Platform::Input::SetCursorLocked(locked);
        }
    }

    void PlayerController::AddLookInput(float yawDegrees, float pitchDegrees)
    {
        m_yaw += yawDegrees;
        m_pitch = Math::Clamp(m_pitch + pitchDegrees, -MaxLookPitch, MaxLookPitch);
    }
}
