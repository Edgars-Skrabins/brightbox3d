#pragma once

#include "Core/FaultGuard.h"
#include "GameTestRunner.h"
#include "Level/Level.h"
#include "Platform/Window.h"
#include "PlayerCommandLine.h"
#include "Runtime/GameManifest.h"
#include "Runtime/GameModule.h"
#include "Runtime/InputScript.h"
#include "Runtime/ProfileReport.h"
#include "Runtime/RenderContext.h"
#include "Runtime/RunReport.h"

#include <filesystem>
#include <memory>
#include <string>

namespace DeimosForge::Player
{
    class PlayerApplication
    {
    public:
        explicit PlayerApplication(const PlayerOptions& options);
        int Execute();

    private:
        enum class FrameCapture
        {
            None,
            Screenshot
        };

        bool Initialize();
        bool RunGame();
        bool RunFrames();
        bool RunTests();
        void Shutdown();
        [[noreturn]] void CloseAfterFault(const Core::Fault& fault);
        bool OpenProject();
        bool OpenPackagedGame();
        bool CreateWindowAndDevice();
        bool LoadPackages() const;
        bool LoadInputScript();
        bool LoadGameModule();
        void ShowFailure(const std::string& message) const;
        bool LoadLevel();
        void SubscribeInput();
        void AdvanceFrame(Level::Level& level, int frame, float deltaTime);
        bool PresentFrame(Level::Level& level, FrameCapture capture);
        void RenderFrame(RHI::CommandList& commands, Level::Level& level, RHI::Texture& target);
        std::unique_ptr<RHI::Texture> CreateTarget(uint32_t width, uint32_t height, RHI::Format format);
        void SaveScreenshot(RHI::Texture* image);
        void SaveProfile();

        PlayerOptions m_options;
        Runtime::RunReport m_report;
        Runtime::GameManifest m_manifest;
        std::filesystem::path m_root;
        std::filesystem::path m_modulePath;
        Runtime::InputScript m_inputScript;
        std::unique_ptr<Platform::Window> m_window;
        std::unique_ptr<Runtime::RenderContext> m_renderContext;
        std::unique_ptr<RHI::Texture> m_textureTarget;
        Runtime::ProfileReport m_profile;
        Runtime::GameModule m_module;
        std::unique_ptr<Level::Level> m_level;
        std::unique_ptr<GameTestRunner> m_testRunner;
    };
}
