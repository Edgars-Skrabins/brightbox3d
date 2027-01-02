#include "EditorPlaySession.h"

#include "Core/Log.h"
#include "EditorApplication.h"
#include "EditorText.h"
#include "Framework/Camera.h"
#include "Platform/Input.h"
#include "ProfileMarkers.h"
#include "Rendering/Renderer.h"
#include "Runtime/WindowSetup.h"

#include <utility>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr uint64_t PlayViewId = 0x504C4159;
    }

    EditorPlaySession::EditorPlaySession(EditorContext& context, EditorApplication& application) : PlaySession(context, &application.GetRenderContext()), m_application(application)
    {
    }

    EditorPlaySession::~EditorPlaySession()
    {
        if (IsActive())
        {
            Stop();
        }
    }

    bool EditorPlaySession::LoadInputScript(const std::filesystem::path& path)
    {
        if (path.empty())
        {
            return true;
        }
        Core::Result<Runtime::InputScript> script = Runtime::InputScript::Load(path);
        if (!script)
        {
            Core::Log::Error(script.GetError().GetText());
            return false;
        }
        m_inputScript = std::move(*script);
        return true;
    }

    bool EditorPlaySession::Start()
    {
        m_wantsStop = false;
        m_frame = 0;
        if (!PlaySession::Start())
        {
            return false;
        }
        const Framework::WindowSettings& settings = m_host->GetWindowSettings();
        m_window = std::make_unique<Platform::Window>(Runtime::WindowSetup::GetWindowDesc(Text(EditorText::PlayModeWindowTitle, m_context.GetProjectService().GetProject().GetName()), settings));
        if (m_window->IsValid())
        {
            m_swapchain = m_application.GetDevice().CreateSwapchain(*m_window, Runtime::WindowSetup::GetPresentMode(settings));
        }
        if (!m_swapchain)
        {
            Core::Log::Error(Text(EditorText::PlayModeWindowFailed));
            PlaySession::Stop();
            m_window.reset();
            return false;
        }
        Runtime::WindowSetup::ApplyMode(*m_window, settings.mode);
        m_host->OnLevelClosing.Subscribe([this](Level::Level&) { m_application.GetRenderer().ReleaseView(PlayViewId); });
        m_host->OnWindowSettingsChanged.Subscribe([this](const Framework::WindowSettings& settings, Framework::WindowChange change)
        {
            Runtime::WindowSetup::ApplyChange(*m_window, *m_swapchain, settings, change);
        });
        m_window->OnCloseRequested.Subscribe([this] { m_wantsStop = true; });
        m_window->OnKey.Subscribe([this](const Platform::KeyEvent& event)
        {
            if (event.down && event.key == Platform::Key::Escape && m_window->GetCursorMode() == Platform::CursorMode::Locked)
            {
                m_window->SetCursorMode(Platform::CursorMode::Normal);
            }
        });
        if (m_inputScript)
        {
            m_window->SetInputSource(Platform::InputSource::Script);
        }
        Platform::Input::SetWindow(m_window.get());
        m_window->Focus();
        return true;
    }

    bool EditorPlaySession::IsAutomated() const
    {
        return m_application.IsAutomatedRun();
    }

    void EditorPlaySession::ReleaseView()
    {
        m_application.GetDevice().WaitIdle();
        if (m_window)
        {
            m_window->SetCursorMode(Platform::CursorMode::Normal);
        }
        Platform::Input::SetWindow(nullptr);
        m_application.GetRenderer().ReleaseView(PlayViewId);
        m_swapchain.reset();
        m_window.reset();
        m_wantsStop = false;
        m_hasRenderFault = false;
    }

    void EditorPlaySession::FinishFrame()
    {
        if (m_hasRenderFault)
        {
            Abandon();
        }
    }

    void EditorPlaySession::FocusWindow()
    {
        if (m_window)
        {
            m_window->Focus();
        }
    }

    void EditorPlaySession::Tick(float deltaTime)
    {
        if (!IsActive())
        {
            return;
        }
        Core::ProfileScope scope(ProfileMarkers::PlayMode);
        if (m_window && m_window->ShouldClose())
        {
            m_wantsStop = true;
        }
        ++m_frame;
        if (m_window)
        {
            if (m_inputScript)
            {
                m_inputScript->Apply(m_frame, m_window->GetInput());
            }
            m_window->UpdateGamepads();
            m_window->GetInput().BeginFrame();
        }
        PlaySession::Tick(deltaTime);
    }

    void EditorPlaySession::Render(RHI::CommandList& commands)
    {
        if (!IsActive() || !m_swapchain || !m_window || m_window->IsMinimized())
        {
            return;
        }
        RenderTo(commands, m_swapchain->AcquireNextTexture());
    }

    void EditorPlaySession::RenderTo(RHI::CommandList& commands, RHI::Texture* backbuffer)
    {
        if (backbuffer && IsActive() && !m_hasRenderFault)
        {
            m_hasRenderFault = !RunGuarded([&] { RenderLevel(commands, *backbuffer); });
        }
    }

    void EditorPlaySession::RenderLevel(RHI::CommandList& commands, RHI::Texture& backbuffer)
    {
        Level::Level& level = *GetLevel();
        Framework::Camera* camera = Framework::Camera::FindActive(level);
        if (camera)
        {
            Rendering::RenderView view = camera->BuildRenderView(backbuffer.GetWidth(), backbuffer.GetHeight(), PlayViewId);
            m_application.GetRenderer().Render(commands, &level, view, &backbuffer);
            m_application.GetRenderContext().DrawOverlays(commands, *camera, level, backbuffer, m_window.get());
        }
        else
        {
            RHI::RenderPassDesc pass;
            pass.colors.push_back({ &backbuffer, 0, 0, RHI::LoadAction::Clear, { 0.05f, 0.05f, 0.06f, 1.0f } });
            pass.debugName = "Clear";
            commands.BeginRenderPass(pass);
            commands.EndRenderPass();
        }
    }
}
