#include "Framework/PlayerController.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Framework/Camera.h"
#include "Framework/GameModeBase.h"
#include "Framework/PlayableLevelObject.h"
#include "Level/Level.h"
#include "Platform/Input.h"
#include "Reflection/GameCall.h"

namespace DeimosForge::Framework
{
    using Reflection::GameCall;
    using Reflection::GameCallback;

    namespace
    {
        constexpr float MaxLookPitch = 89.0f;
        constexpr int32_t ViewTargetPriority = 100;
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
