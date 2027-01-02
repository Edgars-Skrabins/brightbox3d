#include "UI/CameraScreen.h"

#include "Framework/Camera.h"
#include "Framework/CameraOverlay.h"
#include "Framework/GameModeBase.h"
#include "Framework/PlayableLevelObject.h"
#include "Level/Level.h"
#include "Level/LevelBehavior.h"
#include "UI/ProfileMarkers.h"
#include "UI/ScreenRenderer.h"

namespace DeimosForge::UI
{
    namespace
    {
        Framework::PlayerController* FindViewingController(const Framework::Camera& camera, Level::Level& level, Framework::GameModeBase* gameMode)
        {
            auto* owner = Reflection::Cast<Framework::PlayableLevelObject>(camera.GetOwnerId().IsValid() ? level.FindObject(camera.GetOwnerId()) : nullptr);
            if (owner && owner->GetController())
            {
                return owner->GetController();
            }
            return gameMode ? gameMode->GetPlayerController(0) : nullptr;
        }

        BindingRoots BuildBindingRoots(const Framework::Camera& camera, Level::Level& level)
        {
            Framework::GameModeBase* gameMode = Framework::GameModeBase::Get(level);
            Framework::PlayerController* controller = FindViewingController(camera, level, gameMode);
            BindingRoots roots;
            roots.level = &level;
            roots.Set(BindingRoot::Player, controller ? static_cast<Reflection::EngineObject*>(controller->GetPlayable()) : nullptr);
            roots.Set(BindingRoot::GameMode, gameMode);
            roots.Set(BindingRoot::GameState, gameMode ? gameMode->GetGameState() : nullptr);
            roots.Set(BindingRoot::Controller, controller);
            roots.Set(BindingRoot::LevelBehavior, Level::LevelBehavior::Get(level));
            return roots;
        }

        class CameraScreenOverlay final : public Framework::CameraOverlay
        {
        public:
            CameraScreenOverlay(RHI::Device& device, Rendering::ShaderLibrary& shaders, Rendering::GpuResourceCache& resources)
            {
                ScreenRenderer::Get().Initialize(device, shaders, resources);
            }

            ~CameraScreenOverlay() override
            {
                ScreenRenderer::Get().Shutdown();
            }

            Core::ProfileMarker GetMarker() const override { return ProfileMarkers::Screen; }

            void Draw(RHI::CommandList& commands, Framework::Camera& camera, Level::Level& level, RHI::Texture& target, Platform::Window* window) override
            {
                ScreenRenderer::Get().ReleaseDestroyedCameras(level);
                const CameraScreen* component = camera.GetComponent<CameraScreen>();
                Core::Guid screen = component && component->IsEnabled() ? component->GetScreen().guid : Core::Guid();
                ScreenRenderer::Get().RenderScreen(commands, camera.GetId(), screen, BuildBindingRoots(camera, level), &target, window);
            }

            void OnLevelClosed() override
            {
                ScreenRenderer::Get().ClearDocuments();
            }
        };

        struct Registration
        {
            Registration()
            {
                Framework::CameraOverlay::GetFactories().Register<CameraScreenOverlay>();
            }
        };

        Registration s_registration;
    }
}
