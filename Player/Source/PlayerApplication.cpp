#include "PlayerApplication.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Profiler.h"
#include "Framework/Camera.h"
#include "GameLevel.h"
#include "Level/LevelSerializer.h"
#include "Platform/AutoreleasePool.h"
#include "Platform/Input.h"
#include "Platform/Shell.h"
#include "Reflection/GameCall.h"
#include "Rendering/DebugDraw.h"
#include "Rendering/TextureCapture.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/EngineStamp.h"
#include "Runtime/FrameClock.h"
#include "Runtime/GameSources.h"
#include "Runtime/Project.h"
#include "Runtime/ProjectUpgrade.h"
#include "Runtime/SaveDirectory.h"
#include "Runtime/WindowSetup.h"

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace DeimosForge::Player
{
    namespace
    {
        constexpr uint64_t PlayerViewId = 0x504C5952;
        constexpr const char* ShadowModulePrefix = "Player_";
        constexpr uint32_t TextureTargetWidth = 1280;
        constexpr uint32_t TextureTargetHeight = 720;
        constexpr int CrashExitCode = 3;

        std::string CollectLog()
        {
            std::string text;
            Core::Log::ForEach([&](const Core::LogEntry& entry) { text += entry.timestamp + " " + entry.message + (entry.file.empty() ? "" : " (" + entry.file + ":" + std::to_string(entry.line) + ")") + "\n"; });
            return text;
        }
    }

    PlayerApplication::PlayerApplication(const PlayerOptions& options) : m_options(options), m_report(options.results)
    {
    }

    int PlayerApplication::Execute()
    {
        bool succeeded = false;
        std::optional<Core::Fault> fault = Core::FaultGuard::Run([&]
        {
            if (Initialize())
            {
                succeeded = RunsTests(m_options) ? RunTests() : RunGame();
                Shutdown();
            }
        });
        if (fault)
        {
            CloseAfterFault(*fault);
        }
        if (IsAutomated(m_options))
        {
            return m_report.Finish();
        }
        return succeeded ? 0 : 1;
    }

    void PlayerApplication::CloseAfterFault(const Core::Fault& fault)
    {
        Reflection::GameCall::ReportStepFault(fault);
        std::filesystem::path log = m_root / Runtime::BuildLayout::CrashLogFileName;
        if (!Core::FileSystem::WriteText(log, CollectLog()))
        {
            log = std::filesystem::temp_directory_path() / Runtime::BuildLayout::CrashLogFileName;
            static_cast<void>(Core::FileSystem::WriteText(log, CollectLog()));
        }
        Core::Log::Error(Core::Text(Core::EngineText::PlayerCrashed, log.string()));
        if (!IsAutomated(m_options))
        {
            Platform::Shell::ShowError(m_manifest.name, Core::Text(Core::EngineText::PlayerCrashedMessage, m_manifest.name, log.string()));
        }
        if (m_testRunner)
        {
            m_testRunner->ReportCrash();
        }
        int exitCode = m_report.Finish(CrashExitCode);
        std::fflush(nullptr);
        std::_Exit(exitCode);
    }

    bool PlayerApplication::Initialize()
    {
        bool opened = m_options.project.empty() ? OpenPackagedGame() : OpenProject();
        if (!opened || !CreateWindowAndDevice())
        {
            return false;
        }
        if (!LoadInputScript() || !LoadGameModule())
        {
            return false;
        }
        SubscribeInput();
        return true;
    }

    bool PlayerApplication::OpenProject()
    {
        Runtime::Project project;
        Core::Result<void> opened = Runtime::ProjectUpgrade::RequireCompatible(m_options.project);
        if (opened)
        {
            opened = project.Open(m_options.project);
        }
        if (!opened)
        {
            Core::Log::Error(Core::Text(Core::EngineText::PlayerCannotOpenProject, opened.GetError().GetText()));
            return false;
        }
        m_report.SetProject(project.GetName(), project.GetRoot());
        if (std::filesystem::exists(project.GetGameModulePath()) && !Runtime::EngineStamp::IsCurrent(project.GetBinariesDirectory()))
        {
            Core::Log::Error(Core::Text(Core::EngineText::PlayerModuleOutdated));
            return false;
        }
        bool hasSources = Runtime::GameSources::HasSources(project);
        if (hasSources && !Runtime::GameSources::IsModuleCurrent(project))
        {
            Core::Log::Error(Core::Text(Core::EngineText::PlayerScriptsNotCompiled));
            return false;
        }
        m_manifest.AssignFromProject(project);
        if (!hasSources)
        {
            m_manifest.gameModule.clear();
        }
        if (!LoadPackages())
        {
            return false;
        }
        m_manifest.ApplyProfile();
        m_root = project.GetRoot();
        m_modulePath = project.GetGameModulePath();
        Reflection::GameErrors::SetSourceRoot(project.GetScriptsDirectory());
        Assets::AssetDatabase::Get().Open(m_root, Assets::AssetDatabaseMode::Editor);
        return true;
    }

    bool PlayerApplication::OpenPackagedGame()
    {
        m_root = Core::FileSystem::ExecutableDirectory();
        if (Core::Result<void> loaded = m_manifest.Load(Runtime::BuildLayout::GetManifestPath(m_root)); !loaded)
        {
            Core::Log::Error(Core::Text(Core::EngineText::PlayerCannotReadManifest, Runtime::GameManifest::FileName, loaded.GetError().GetText()));
            return false;
        }
        if (!LoadPackages())
        {
            return false;
        }
        m_manifest.ApplyProfile();
        m_modulePath = Runtime::BuildLayout::GetGameModulePath(m_root, m_manifest.gameModule);
        m_report.SetProject(m_manifest.name, m_root);
        Assets::AssetDatabase::Get().Open(m_root, Assets::AssetDatabaseMode::Cooked);
        return true;
    }

    bool PlayerApplication::CreateWindowAndDevice()
    {
        Framework::WindowSettings settings = m_manifest.GetWindowSettings();
        m_window = std::make_unique<Platform::Window>(Runtime::WindowSetup::GetWindowDesc(m_manifest.name, settings));
        if (!m_window->IsValid())
        {
            return false;
        }
        m_renderContext = Runtime::RenderContext::Create(RendersToTexture(m_options) ? nullptr : m_window.get(), Runtime::RenderContext::DefaultShaderDirectory(), Runtime::WindowSetup::GetPresentMode(settings));
        Runtime::WindowSetup::ApplyMode(*m_window, settings.mode);
        if (!m_renderContext)
        {
            return false;
        }
        if (RendersToTexture(m_options))
        {
            m_textureTarget = CreateTarget(TextureTargetWidth, TextureTargetHeight, RHI::Format::BGRA8Unorm);
        }
        return true;
    }

    bool PlayerApplication::LoadPackages() const
    {
        if (Core::Result<void> loaded = Runtime::EnginePackages::LoadLibraries(m_manifest.packageLibraries); !loaded)
        {
            ShowFailure(loaded.GetError().GetText());
            return false;
        }
        return true;
    }

    bool PlayerApplication::LoadInputScript()
    {
        if (m_options.input.empty())
        {
            return true;
        }
        Core::Result<Runtime::InputScript> script = Runtime::InputScript::Load(m_options.input);
        if (!script)
        {
            Core::Log::Error(script.GetError().GetText());
            return false;
        }
        m_inputScript = std::move(*script);
        return true;
    }

    bool PlayerApplication::LoadGameModule()
    {
        if (m_manifest.gameModule.empty())
        {
            return true;
        }
        std::filesystem::path shadow = std::filesystem::temp_directory_path() / Core::EngineName / (ShadowModulePrefix + m_manifest.gameModule);
        if (Core::Result<void> loaded = m_module.Load(m_modulePath, m_manifest.gameModule, shadow); !loaded)
        {
            ShowFailure(Core::Text(Core::EngineText::PlayerModuleLoadFailed, loaded.GetError().GetText()));
            return false;
        }
        return true;
    }

    void PlayerApplication::ShowFailure(const std::string& message) const
    {
        Core::Log::Error(message);
        if (!IsAutomated(m_options))
        {
            Platform::Shell::ShowError(m_manifest.name, message);
        }
    }

    std::filesystem::path PlayerApplication::GetSaveDirectory() const
    {
        if (IsAutomated(m_options))
        {
            return Runtime::SaveDirectory::ResetForAutomatedRun(m_root);
        }
        return m_options.project.empty() ? Runtime::SaveDirectory::ForPackagedGame() : Runtime::SaveDirectory::ForProject(m_root);
    }

    std::unique_ptr<Framework::GameHost> PlayerApplication::CreateHost()
    {
        Framework::ObjectIds objectIds = IsAutomated(m_options) ? Framework::ObjectIds::Numbered : Framework::ObjectIds::Random;
        auto host = std::make_unique<Framework::GameHost>(Framework::GameHostSettings{ .saveDirectory = GetSaveDirectory(), .window = m_manifest.GetWindowSettings(), .objectIds = objectIds });
        host->OnLevelClosing.Subscribe([this](Level::Level&)
        {
            m_renderContext->GetDevice().WaitIdle();
            m_renderContext->GetRenderer().ReleaseView(PlayerViewId);
            m_renderContext->OnLevelClosed();
        });
        if (RHI::Swapchain* swapchain = m_renderContext->GetSwapchain())
        {
            host->OnWindowSettingsChanged.Subscribe([this, swapchain](const Framework::WindowSettings& settings, Framework::WindowChange change)
            {
                Runtime::WindowSetup::ApplyChange(*m_window, *swapchain, settings, change);
            });
        }
        return host;
    }

    bool PlayerApplication::StartGame()
    {
        Core::Result<std::unique_ptr<Level::Level>> level = GameLevel::Load(m_manifest, m_options.level);
        if (!level)
        {
            Core::Log::Error(Core::Text(Core::EngineText::PlayerLevelFailed, level.GetError().GetText()));
            return false;
        }
        m_host = CreateHost();
        m_host->Start(std::move(*level));
        return true;
    }

    void PlayerApplication::SubscribeInput()
    {
        Platform::Window& window = *m_window;
        Platform::Input::SetWindow(&window);
        if (!m_options.input.empty() || RunsTests(m_options))
        {
            window.SetInputSource(Platform::InputSource::Script);
        }
        window.OnKey.Subscribe([&window](const Platform::KeyEvent& event)
        {
            if (event.down && event.key == Platform::Key::Escape && window.GetCursorMode() == Platform::CursorMode::Locked)
            {
                window.SetCursorMode(Platform::CursorMode::Normal);
            }
        });
    }

    void PlayerApplication::RenderFrame(RHI::CommandList& commands, Level::Level& level, RHI::Texture& target)
    {
        if (Framework::Camera* camera = Framework::Camera::FindActive(level))
        {
            m_renderContext->GetRenderer().Render(commands, &level, camera->BuildRenderView(target.GetWidth(), target.GetHeight(), PlayerViewId), &target);
            m_renderContext->DrawOverlays(commands, *camera, level, target, m_window.get());
            return;
        }
        RHI::RenderPassDesc pass;
        pass.colors.push_back({ &target, 0, 0, RHI::LoadAction::Clear, { 0.0f, 0.0f, 0.0f, 1.0f } });
        pass.debugName = "Clear";
        commands.BeginRenderPass(pass);
        commands.EndRenderPass();
    }

    std::unique_ptr<RHI::Texture> PlayerApplication::CreateTarget(uint32_t width, uint32_t height, RHI::Format format)
    {
        RHI::TextureDesc desc;
        desc.width = width;
        desc.height = height;
        desc.format = format;
        desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
        return m_renderContext->GetDevice().CreateTexture(desc);
    }

    void PlayerApplication::SaveScreenshot(RHI::Texture* image)
    {
        if (!image || !Rendering::SavePng(m_renderContext->GetDevice(), *image, m_options.screenshot))
        {
            Core::Log::Error(Core::Text(Core::EngineText::ScreenshotFailed, m_options.screenshot.string()));
            return;
        }
        m_report.AddScreenshot(m_options.screenshot);
        Core::Log::Info(Core::Text(Core::EngineText::SavedScreenshot, m_options.screenshot.string()));
    }

    void PlayerApplication::AdvanceFrame(Framework::GameHost& host, int frame, float deltaTime)
    {
        m_inputScript.Apply(frame, m_window->GetInput());
        m_window->GetInput().BeginFrame();
        host.Update(deltaTime);
        Rendering::DebugDraw::Advance(deltaTime);
        m_report.CountFrame();
    }

    bool PlayerApplication::PresentFrame(Level::Level& level, FrameCapture capture)
    {
        RHI::Device& device = m_renderContext->GetDevice();
        RHI::Swapchain* swapchain = m_renderContext->GetSwapchain();
        m_renderContext->GetResources().ProcessInvalidations();
        RHI::CommandList& commands = device.BeginFrame();
        RHI::Texture* target = swapchain ? swapchain->AcquireNextTexture() : m_textureTarget.get();
        std::unique_ptr<RHI::Texture> image;
        if (target)
        {
            RenderFrame(commands, level, *target);
        }
        if (target && capture == FrameCapture::Screenshot)
        {
            image = CreateTarget(target->GetWidth(), target->GetHeight(), target->GetFormat());
            commands.CopyTexture(target, image.get());
        }
        device.EndFrame(swapchain ? std::vector<RHI::Swapchain*>{ swapchain } : std::vector<RHI::Swapchain*>());
        Rendering::DebugDraw::Clear();
        if (capture == FrameCapture::Screenshot)
        {
            SaveScreenshot(image.get());
        }
        if (device.IsLost())
        {
            ShowFailure(Core::Text(Core::EngineText::GraphicsDeviceLost));
            return false;
        }
        return true;
    }

    bool PlayerApplication::RunGame()
    {
        if (!StartGame())
        {
            return false;
        }
        if (m_options.profile.empty())
        {
            return RunFrames();
        }
        Core::ProfileRecorder recorder([this](const Core::ProfileFrame& frame) { m_profile.AddFrame(frame); });
        bool succeeded = RunFrames();
        SaveProfile();
        return succeeded;
    }

    void PlayerApplication::SaveProfile()
    {
        RHI::Device& device = m_renderContext->GetDevice();
        device.WaitIdle();
        Core::Profiler::Flush();
        const Assets::AssetRecord* level = Assets::AssetDatabase::Get().FindRecord(m_host->GetLevel()->GetAsset());
        if (!m_profile.Save(m_options.profile, { .device = device.GetName(), .level = level ? level->path : std::string(), .gpuMemory = device.GetMemoryUsage() }))
        {
            Core::Log::Error(Core::Text(Core::EngineText::ProfileFailed, m_options.profile.string()));
        }
    }

    bool PlayerApplication::RunFrames()
    {
        Runtime::FrameClock clock(IsAutomated(m_options) ? Runtime::FrameTiming::Fixed : Runtime::FrameTiming::RealTime);
        for (int frame = 1; !m_window->ShouldClose(); ++frame)
        {
            Platform::AutoreleasePool pool;
            Platform::Window::PollEvents();
            m_window->UpdateGamepads();
            AdvanceFrame(*m_host, frame, clock.Tick());
            bool isLast = m_host->IsQuitRequested() || (m_options.frames > 0 && frame >= m_options.frames);
            if (m_window->IsMinimized() && !IsAutomated(m_options))
            {
                if (isLast)
                {
                    return true;
                }
                Rendering::DebugDraw::Clear();
                Runtime::FrameClock::WaitWhileMinimized();
                continue;
            }
            if (!PresentFrame(*m_host->GetLevel(), isLast && !m_options.screenshot.empty() ? FrameCapture::Screenshot : FrameCapture::None))
            {
                return false;
            }
            Core::Profiler::EndFrame();
            if (!m_options.profile.empty())
            {
                m_profile.AddStatistics(m_renderContext->GetRenderer().GetStatistics());
            }
            if (isLast)
            {
                return true;
            }
        }
        if (IsAutomated(m_options))
        {
            Core::Log::Error(Core::Text(Core::EngineText::RunClosedEarly));
        }
        return true;
    }

    bool PlayerApplication::RunTests()
    {
        m_testRunner = std::make_unique<GameTestRunner>(m_report, m_manifest, [this] { return CreateHost(); }, [this](Framework::GameHost& host, int frame)
        {
            Platform::AutoreleasePool pool;
            Platform::Window::PollEvents();
            AdvanceFrame(host, frame, Runtime::FrameClock::AutomatedDeltaTime);
            PresentFrame(*host.GetLevel(), FrameCapture::None);
            m_renderContext->GetDevice().WaitIdle();
        });
        m_testRunner->Run(m_options.testName);
        return true;
    }

    void PlayerApplication::Shutdown()
    {
        m_renderContext->GetDevice().WaitIdle();
        std::unique_ptr<Level::Level> level = m_host ? m_host->Stop() : nullptr;
        m_textureTarget.reset();
        m_renderContext.reset();
        level.reset();
        Level::LevelObjectLibrary::Get().Clear();
        m_module.Unload();
        Platform::Input::SetWindow(nullptr);
        Assets::AssetDatabase::Get().Close();
    }
}
