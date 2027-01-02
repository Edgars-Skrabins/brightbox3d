#pragma once

#include "CreateScriptDialog.h"
#include "EditorCommandLine.h"
#include "EditorContext.h"
#include "FrameCapture.h"
#include "GameFaultDialog.h"
#include "LevelConflictDialog.h"
#include "NewLevelDialog.h"
#include "Scripts/PendingScriptComponent.h"
#include "Panels/EditorPanel.h"
#include "Platform/Window.h"
#include "RecoveryDialog.h"
#include "Runtime/RenderContext.h"
#include "Runtime/RunReport.h"
#include "UnsavedChangesDialog.h"

#include <memory>
#include <string>
#include <vector>

namespace DeimosForge::Editor
{
    class AssetsPanel;
    class EditorDockSpace;
    class EditorGui;
    class EditorPlaySession;
    class HotReload;
    class LevelContentsPanel;
    class LevelViewPanel;
    class PanelHost;
    class PlayModeController;
    class PreferencesPanel;
    class ProjectSession;
    class ProjectSettingsPanel;
    class StartupActions;
    class TexturePreviews;
    class ThumbnailCache;
    class TilePalettePanel;

    struct ViewRenderRequest
    {
        Rendering::RenderView view;
        RHI::Texture* target = nullptr;
    };

    class EditorApplication
    {
    public:
        explicit EditorApplication(const EditorOptions& options);
        ~EditorApplication();

        int Execute();

        bool IsAutomatedRun() const { return IsAutomated(m_options); }
        Runtime::RunReport& GetReport() { return m_report; }
        EditorContext& GetContext() { return m_context; }
        RHI::Device& GetDevice() { return m_renderContext->GetDevice(); }
        RHI::Swapchain& GetSwapchain() { return *m_renderContext->GetSwapchain(); }
        Runtime::RenderContext& GetRenderContext() { return *m_renderContext; }
        Rendering::Renderer& GetRenderer() { return m_renderContext->GetRenderer(); }
        Rendering::GpuResourceCache& GetResources() { return m_renderContext->GetResources(); }
        Rendering::ShaderLibrary& GetShaders() { return m_renderContext->GetShaders(); }
        ThumbnailCache& GetThumbnails() { return *m_thumbnails; }
        TexturePreviews& GetTexturePreviews() { return *m_texturePreviews; }
        Platform::Window& GetWindow() { return *m_window; }
        HotReload* GetHotReload() { return m_hotReload.get(); }
        EditorPlaySession* GetPlaySession() { return m_playSession.get(); }
        LevelViewPanel* GetActiveLevelView();
        LevelContentsPanel* GetLevelContents();
        AssetsPanel* GetAssets();
        TilePalettePanel* GetTilePalette();
        Math::Vector3 GetSpawnPoint();
        void SetActivePanel(const EditorPanel& panel);
        EditorPanel& CreatePanel(EditorWindow type);
        void AddPanelToDock(EditorWindow type, ImGuiID node);

        void RequestRender(const ViewRenderRequest& request) { m_renderRequests.push_back(request); }
        void RequestPlay();
        void RequestStop();
        void OpenProjectSettings();
        void OpenPreferences();
        void OpenNewLevelDialog();
        void OpenCreateScriptDialog(const CreateScriptRequest& request);
        CreateScriptRequest DefaultScriptRequest();
        PendingScriptComponent& GetPendingScriptComponent() { return m_pendingScriptComponent; }
        Core::Result<void, EditorError> WriteGame();
        void BuildGame();
        void RequestOpenLevel(const Core::Guid& level);
        void RequestNewLevel(const std::string& relativePath);
        void RequestCloseProject();
        void RequestPackageChange(std::function<bool()> change);
        void RequestOpenLevelObject(const Core::Guid& asset);
        void RequestCloseLevelObjectEditor();
        void RequestExit();
        void Close();
        void ResetLayout();
        void OpenFileInEditor(const std::string& path, int line);
        void RevealInFileBrowser(const std::filesystem::path& path);

    private:
        bool Initialize();
        void Run();
        void Shutdown();
        bool CreateWindowAndDevice();
        void CreateGui();
        void CreatePanels();
        void CreateSessions();
        void SubscribeHotReloadEvents();
        void SubscribeWindowEvents();
        void Frame(float deltaTime);
        void Update(float deltaTime);
        void DrawEditor();
        void DrawDialogs();
        void RenderFrame();
        void HandleEditingErrors();
        void CloseAfterDeviceLoss();
        void CloseByHand();
        void UpdateTitle();

        EditorOptions m_options;
        Runtime::RunReport m_report;
        std::unique_ptr<Platform::Window> m_window;
        std::unique_ptr<Runtime::RenderContext> m_renderContext;
        std::unique_ptr<EditorGui> m_gui;
        std::unique_ptr<ThumbnailCache> m_thumbnails;
        std::unique_ptr<TexturePreviews> m_texturePreviews;
        std::unique_ptr<PanelHost> m_panels;
        std::unique_ptr<EditorDockSpace> m_dockSpace;
        std::unique_ptr<ProjectSettingsPanel> m_projectSettings;
        std::unique_ptr<PreferencesPanel> m_preferences;
        std::unique_ptr<EditorPlaySession> m_playSession;
        std::unique_ptr<PlayModeController> m_playMode;
        std::unique_ptr<HotReload> m_hotReload;
        std::unique_ptr<ProjectSession> m_project;
        std::unique_ptr<StartupActions> m_startupActions;
        FrameCapture m_frameCapture;
        EditorContext m_context;
        std::vector<ViewRenderRequest> m_renderRequests;
        NewLevelDialog m_newLevelDialog;
        CreateScriptDialog m_createScriptDialog;
        UnsavedChangesDialog m_unsavedChangesDialog;
        LevelConflictDialog m_levelConflictDialog;
        RecoveryDialog m_recoveryDialog;
        GameFaultDialog m_gameFaultDialog;
        PendingScriptComponent m_pendingScriptComponent;
        std::string m_lastTitle;
        bool m_running = true;
    };
}
