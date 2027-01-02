#include "EditorApplication.h"

#include "Commands/CommandRegistry.h"
#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Core/Profiler.h"
#include "CreateMenuRegistry.h"
#include "EditorCommands.h"
#include "EditorCreateMenu.h"
#include "EditorDockSpace.h"
#include "EditorGui.h"
#include "EditorLayout.h"
#include "EditorPlaySession.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "EditorTitle.h"
#include "GameBuilder.h"
#include "HotReload.h"
#include "MainMenu.h"
#include "PanelHost.h"
#include "PanelLayoutFile.h"
#include "Panels/Assets/AssetFileImport.h"
#include "Panels/AssetsPanel.h"
#include "Panels/LevelContentsPanel.h"
#include "Panels/LevelViewPanel.h"
#include "Panels/PreferencesPanel.h"
#include "Panels/ProjectSettingsPanel.h"
#include "Panels/TilePalettePanel.h"
#include "PlayModeController.h"
#include "Platform/AutoreleasePool.h"
#include "Platform/Shell.h"
#include "ProjectSession.h"
#include "Reflection/GameErrors.h"
#include "Rendering/DebugDraw.h"
#include "Runtime/FrameClock.h"
#include "StartupActions.h"
#include "TexturePreviews.h"
#include "Thumbnails.h"
#include "UserSettings.h"

#include <imgui.h>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr int DefaultWindowWidth = 1600;
        constexpr int DefaultWindowHeight = 960;
    }

    EditorApplication::EditorApplication(const EditorOptions& options) : m_options(options), m_report(options.results), m_panels(std::make_unique<PanelHost>(*this))
    {
    }

    EditorApplication::~EditorApplication()
    {
        Shutdown();
    }

    int EditorApplication::Execute()
    {
        bool initialized = Initialize();
        if (initialized)
        {
            Run();
        }
        Shutdown();
        if (IsAutomated(m_options))
        {
            return m_report.Finish();
        }
        return initialized ? 0 : 1;
    }

    bool EditorApplication::Initialize()
    {
        m_frameCapture.Configure(m_options);
        Core::Log::Info(Text(EditorText::EditorStarting, Core::EngineName));
        if (!CreateWindowAndDevice())
        {
            return false;
        }
        CreateGui();
        CreatePanels();
        CreateSessions();
        SubscribeWindowEvents();
        m_dockSpace->RequestPanel(m_options.addPanel);
        if (!m_playSession->LoadInputScript(m_options.input))
        {
            return false;
        }
        m_startupActions->Apply();
        return true;
    }

    bool EditorApplication::CreateWindowAndDevice()
    {
        Platform::WindowDesc desc;
        desc.title = Core::EngineName;
        desc.width = DefaultWindowWidth;
        desc.height = DefaultWindowHeight;
        desc.maximized = true;
        m_window = std::make_unique<Platform::Window>(desc);
        if (!m_window->IsValid())
        {
            return false;
        }
        m_renderContext = Runtime::RenderContext::Create(m_window.get(), Runtime::RenderContext::DefaultShaderDirectory());
        if (!m_renderContext)
        {
            Core::Log::Error(Text(EditorText::NoGraphicsDevice));
            return false;
        }
        Core::Log::Info(Text(EditorText::GraphicsDevice, GetDevice().GetName()));
        return true;
    }

    void EditorApplication::CreateGui()
    {
        RegisterEditorCommands(*this);
        RegisterEditorCreateMenu();
        std::filesystem::path settings = UserSettings::Directory();
        EditorPreferences::Get().Load(settings / EditorLayout::PreferencesFileName);
        m_gui = std::make_unique<EditorGui>(*m_window, GetDevice(), GetShaders(), settings / EditorLayout::LayoutFileName);
    }

    void EditorApplication::CreatePanels()
    {
        m_thumbnails = std::make_unique<ThumbnailCache>(GetDevice(), GetRenderer());
        m_texturePreviews = std::make_unique<TexturePreviews>(GetDevice());
        m_panels->Load(UserSettings::Directory() / PanelLayoutFile::FileName);
        m_dockSpace = std::make_unique<EditorDockSpace>(*this, *m_panels);
        m_projectSettings = std::make_unique<ProjectSettingsPanel>(*this);
        m_preferences = std::make_unique<PreferencesPanel>();
    }

    void EditorApplication::CreateSessions()
    {
        m_playSession = std::make_unique<EditorPlaySession>(m_context, *this);
        m_context.GetLevelService().SetPlaySession(m_playSession.get());
        m_playMode = std::make_unique<PlayModeController>(m_context, *m_playSession, m_unsavedChangesDialog);
        m_hotReload = std::make_unique<HotReload>(m_context);
        SubscribeHotReloadEvents();
        m_project = std::make_unique<ProjectSession>(*this, *m_panels);
        m_startupActions = std::make_unique<StartupActions>(*this, m_options, *m_project);
    }

    void EditorApplication::SubscribeHotReloadEvents()
    {
        m_context.GetProjectService().OnProjectOpened = [this] { m_hotReload->OnProjectOpened(); };
        m_hotReload->OnCompileFailed = [this]
        {
            m_pendingScriptComponent.Clear();
            if (m_context.GetLevelService().IsPlaying())
            {
                Core::Log::Warning(Text(EditorText::PlayModeStoppedByCompileError));
                RequestStop();
            }
        };
        m_hotReload->OnReloaded = [this]
        {
            m_context.GetLevelService().BumpLevelRevision();
            m_pendingScriptComponent.OnReloaded(m_context);
        };
    }

    void EditorApplication::SubscribeWindowEvents()
    {
        m_window->OnFileDrop.Subscribe([this](const std::vector<std::filesystem::path>& files)
        {
            if (m_context.GetProjectService().HasProject())
            {
                if (AssetsPanel* assets = GetAssets())
                {
                    assets->ImportFiles(files);
                }
                else
                {
                    AssetFileImport::ImportFiles(files, "");
                }
            }
        });
    }

    void EditorApplication::Shutdown()
    {
        if (!m_renderContext)
        {
            return;
        }
        GetDevice().WaitIdle();
        CommandRegistry::Get().Clear();
        CreateMenuRegistry::Get().Clear();
        if (m_playSession && m_playSession->IsActive())
        {
            m_playSession->Stop();
        }
        m_startupActions.reset();
        if (m_project)
        {
            m_project->Close();
        }
        m_project.reset();
        Platform::Shell::Shutdown();
        m_hotReload.reset();
        m_playMode.reset();
        m_playSession.reset();
        m_projectSettings.reset();
        m_dockSpace.reset();
        if (m_panels)
        {
            m_panels->Save(UserSettings::Directory() / PanelLayoutFile::FileName);
        }
        m_panels.reset();
        m_thumbnails.reset();
        m_texturePreviews.reset();
        m_gui.reset();
        m_renderContext.reset();
        m_window.reset();
        Platform::Window::ShutdownPlatform();
    }

    LevelViewPanel* EditorApplication::GetActiveLevelView()
    {
        return m_panels->FindActive<LevelViewPanel>(EditorWindow::LevelView);
    }

    LevelContentsPanel* EditorApplication::GetLevelContents()
    {
        return m_panels->FindActive<LevelContentsPanel>(EditorWindow::LevelContents);
    }

    AssetsPanel* EditorApplication::GetAssets()
    {
        return m_panels->FindAssets();
    }

    TilePalettePanel* EditorApplication::GetTilePalette()
    {
        return m_panels->FindActive<TilePalettePanel>(EditorWindow::TilePalette);
    }

    Math::Vector3 EditorApplication::GetSpawnPoint()
    {
        LevelViewPanel* view = GetActiveLevelView();
        return view ? view->GetSpawnPoint() : Math::Vector3();
    }

    void EditorApplication::SetActivePanel(const EditorPanel& panel)
    {
        m_panels->SetActive(panel);
    }

    EditorPanel& EditorApplication::CreatePanel(EditorWindow type)
    {
        return m_panels->Create(type);
    }

    void EditorApplication::AddPanelToDock(EditorWindow type, ImGuiID node)
    {
        m_panels->AddToDock(type, node);
    }

    void EditorApplication::RequestPlay()
    {
        m_playMode->RequestPlay();
    }

    void EditorApplication::RequestStop()
    {
        m_playMode->RequestStop();
    }

    void EditorApplication::Close()
    {
        m_running = false;
    }

    void EditorApplication::OpenProjectSettings()
    {
        m_projectSettings->Open();
    }

    void EditorApplication::OpenPreferences()
    {
        m_preferences->Open();
    }

    void EditorApplication::OpenCreateScriptDialog(const CreateScriptRequest& request)
    {
        m_createScriptDialog.Open(request);
    }

    CreateScriptRequest EditorApplication::DefaultScriptRequest()
    {
        CreateScriptRequest request;
        if (AssetsPanel* assets = GetAssets(); assets && assets->GetState().root == AssetsRoot::Scripts)
        {
            request.folder = assets->GetState().scriptFolder;
        }
        return request;
    }

    void EditorApplication::OpenNewLevelDialog()
    {
        m_newLevelDialog.Open();
    }

    Core::Result<void, EditorError> EditorApplication::WriteGame()
    {
        if (m_hotReload->IsEngineChanged())
        {
            return EditorError(EditorText::BuildWithChangedEngine);
        }
        if (m_hotReload->GetState() == CompileState::Failed)
        {
            return EditorError(EditorText::BuildWithFailedCompile);
        }
        return GameBuilder::Build(m_context, GameBuilder::DefaultOutput(m_context));
    }

    void EditorApplication::BuildGame()
    {
        if (Core::Result<void, EditorError> built = WriteGame(); !built)
        {
            Core::Log::Error(Text(EditorText::BuildFailed, built.GetError().GetText()));
            return;
        }
        RevealInFileBrowser(GameBuilder::DefaultOutput(m_context));
    }

    void EditorApplication::RequestOpenLevel(const Core::Guid& level)
    {
        m_unsavedChangesDialog.Request([this, level] { m_context.GetLevelService().OpenLevel(level); });
    }

    void EditorApplication::RequestNewLevel(const std::string& relativePath)
    {
        m_unsavedChangesDialog.Request([this, relativePath] { m_context.GetLevelService().NewLevel(relativePath); });
    }

    void EditorApplication::RequestCloseProject()
    {
        m_unsavedChangesDialog.Request([this] { m_project->Close(); });
    }

    void EditorApplication::RequestPackageChange(std::function<bool()> change)
    {
        m_unsavedChangesDialog.Request([this, change = std::move(change)]
        {
            if (change())
            {
                m_project->Reopen();
            }
        });
    }

    void EditorApplication::RequestOpenLevelObject(const Core::Guid& asset)
    {
        LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
        if (m_context.GetLevelService().IsPlaying() || editing.GetEditedLevelObject() == asset)
        {
            return;
        }
        if (!editing.IsEditingLevelObject())
        {
            editing.OpenLevelObjectEditor(asset);
            return;
        }
        m_unsavedChangesDialog.Request([this, asset] { m_context.GetLevelObjectEditService().OpenLevelObjectEditor(asset, EditorChanges::Discard); }, UnsavedChangesScope::EditedLevelObject);
    }

    void EditorApplication::RequestCloseLevelObjectEditor()
    {
        m_unsavedChangesDialog.Request([this] { m_context.GetLevelObjectEditService().CloseLevelObjectEditor(EditorChanges::Discard); }, UnsavedChangesScope::EditedLevelObject);
    }

    void EditorApplication::RequestExit()
    {
        m_unsavedChangesDialog.Request([this] { Close(); });
    }

    void EditorApplication::CloseByHand()
    {
        if (IsAutomated(m_options))
        {
            Core::Log::Error(Core::Text(Core::EngineText::RunClosedEarly));
            Close();
            return;
        }
        RequestExit();
    }

    void EditorApplication::ResetLayout()
    {
        m_dockSpace->RequestReset();
        m_panels->Reset();
    }

    void EditorApplication::OpenFileInEditor(const std::string& path, int line)
    {
        Platform::Shell::OpenInCodeEditor(path, line);
    }

    void EditorApplication::RevealInFileBrowser(const std::filesystem::path& path)
    {
        Platform::Shell::RevealInFileBrowser(path);
    }

    void EditorApplication::UpdateTitle()
    {
        std::string title = EditorTitle::Make(m_context);
        if (title != m_lastTitle)
        {
            m_window->SetTitle(title);
            m_lastTitle = title;
        }
    }

    void EditorApplication::Frame(float deltaTime)
    {
        Update(deltaTime);
        m_gui->BeginFrame(deltaTime);
        CommandRegistry::Get().BeginFrame();
        if (m_context.GetProjectService().HasProject())
        {
            DrawEditor();
        }
        else
        {
            m_project->DrawLauncher();
        }
        m_gui->EndFrame();
        RenderFrame();
        Rendering::DebugDraw::Clear();
        UpdateTitle();
        if (GetDevice().IsLost())
        {
            CloseAfterDeviceLoss();
        }
    }

    void EditorApplication::Update(float deltaTime)
    {
        m_project->ProcessFileChanges();
        m_hotReload->Update();
        m_unsavedChangesDialog.Update(m_context);
        if (!ImGui::IsAnyItemActive() && !ImGui::IsAnyMouseDown())
        {
            m_levelConflictDialog.Update(m_context, IsAutomated(m_options) ? LevelConflictResponse::Report : LevelConflictResponse::Ask);
        }
        m_startupActions->Run();
        m_playMode->Update(deltaTime);
        HandleEditingErrors();
        m_context.GetRecoveryService().Update(deltaTime);
        Rendering::DebugDraw::Advance(deltaTime);
    }

    void EditorApplication::CloseAfterDeviceLoss()
    {
        m_context.GetRecoveryService().KeepForNextSession();
        std::string message = Core::Text(Core::EngineText::GraphicsDeviceLost);
        Core::Log::Error(message);
        if (!IsAutomated(m_options))
        {
            Platform::Shell::ShowError(Core::EngineName, message);
        }
        Close();
    }

    void EditorApplication::HandleEditingErrors()
    {
        if (m_context.GetLevelService().IsPlaying())
        {
            return;
        }
        for (const Reflection::GameError& error : Reflection::GameErrors::Take())
        {
            if (error.kind == Reflection::GameErrorKind::Fault)
            {
                m_gameFaultDialog.Open();
            }
        }
    }

    void EditorApplication::DrawEditor()
    {
        m_panels->RemoveClosed();
        MainMenu::Draw();
        m_dockSpace->Draw();
        m_panels->Draw();
        DrawDialogs();
        if (m_context.GetProjectService().HasProject())
        {
            CommandRegistry::Get().DispatchShortcuts(CommandScope::Global);
        }
    }

    void EditorApplication::DrawDialogs()
    {
        m_projectSettings->Draw();
        m_preferences->Draw();
        m_newLevelDialog.Draw(*this);
        m_createScriptDialog.Draw(*this);
        m_unsavedChangesDialog.Draw();
        m_levelConflictDialog.Draw(m_context);
        m_recoveryDialog.Draw(m_context);
        m_gameFaultDialog.Draw(m_context, [this] { Close(); });
    }

    void EditorApplication::RenderFrame()
    {
        GetResources().ProcessInvalidations();
        RHI::CommandList& commands = GetDevice().BeginFrame();
        m_thumbnails->Update(commands);
        const Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        for (const ViewRenderRequest& request : m_renderRequests)
        {
            GetRenderer().Render(commands, level, request.view, request.target);
        }
        m_renderRequests.clear();
        std::vector<RHI::Swapchain*> present;
        if (m_context.GetLevelService().IsPlaying())
        {
            m_playSession->Render(commands);
            present.push_back(m_playSession->GetSwapchain());
        }
        if (RHI::Texture* backbuffer = GetSwapchain().AcquireNextTexture())
        {
            m_gui->Render(commands, backbuffer);
            present.push_back(&GetSwapchain());
        }
        bool isCounted = !m_startupActions->IsPending();
        if (isCounted)
        {
            m_report.CountFrame();
        }
        bool capture = isCounted && m_frameCapture.CountFrame();
        if (capture)
        {
            if (m_options.play && !m_playSession->IsActive())
            {
                Core::Log::Error(Text(EditorText::PlayModeNotRunning));
            }
            m_frameCapture.Save(GetDevice(), commands, GetSwapchain(), *m_gui, *m_playSession, m_report);
        }
        GetDevice().EndFrame(present);
        m_playSession->FinishFrame();
        if (capture)
        {
            GetDevice().WaitIdle();
            Close();
        }
    }

    void EditorApplication::Run()
    {
        Runtime::FrameClock clock(IsAutomated(m_options) ? Runtime::FrameTiming::Fixed : Runtime::FrameTiming::RealTime);
        while (m_running)
        {
            Platform::AutoreleasePool pool;
            Core::Profiler::EndFrame();
            Platform::Window::PollEvents();
            if (m_window->ShouldClose())
            {
                m_window->SetShouldClose(false);
                m_window->Restore();
                CloseByHand();
            }
            float deltaTime = clock.Tick();
            if (m_window->IsMinimized() && !IsAutomated(m_options) && !m_context.GetLevelService().IsPlaying())
            {
                Runtime::FrameClock::WaitWhileMinimized();
                continue;
            }
            Frame(deltaTime);
        }
    }
}
