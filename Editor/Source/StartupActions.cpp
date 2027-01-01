#include "StartupActions.h"

#include "Core/Log.h"
#include "EditorApplication.h"
#include "EditorText.h"
#include "FrameCapture.h"
#include "HotReload.h"
#include "ProjectSession.h"
#include "Runtime/Project.h"

namespace DeimosForge::Editor
{
    StartupActions::StartupActions(EditorApplication& application, ProjectSession& project, FrameCapture& frameCapture) : m_application(application), m_project(project), m_frameCapture(frameCapture)
    {
    }

    void StartupActions::Apply(const EditorOptions& options)
    {
        m_options = options;
        bool hasActions = m_options.build || m_options.play;
        CreateRequestedProject();
        const std::filesystem::path& project = m_options.createProject.empty() ? m_options.project : m_options.createProject;
        if (!project.empty() && !m_project.Open(project) && hasActions)
        {
            m_application.ReportFailure();
            m_application.Close();
            return;
        }
        SelectRequestedObject();
        m_isPending = hasActions;
    }

    void StartupActions::Run()
    {
        if (!m_isPending)
        {
            return;
        }
        m_frameCapture.RestartCount();
        if (m_application.GetHotReload()->IsCompiling())
        {
            return;
        }
        m_isPending = false;
        if (m_options.build && m_application.GetContext().GetProjectService().HasProject())
        {
            Build();
        }
        if (m_options.play)
        {
            m_application.RequestPlay();
        }
    }

    void StartupActions::CreateRequestedProject() const
    {
        const std::filesystem::path& path = m_options.createProject;
        if (path.empty() || Runtime::Project::IsProjectDirectory(path))
        {
            return;
        }
        Runtime::ProjectKind kind = m_options.create2D ? Runtime::ProjectKind::Game2D : Runtime::ProjectKind::Game3D;
        if (Core::Result<void> created = Runtime::Project::Create(path, path.filename().string(), kind); !created)
        {
            Core::Log::Error(Text(EditorText::CreateProjectFailed, created.GetError().GetText()));
        }
    }

    void StartupActions::SelectRequestedObject() const
    {
        const Level::Level* level = m_application.GetContext().GetLevelService().GetEditLevel();
        if (m_options.select.empty() || !level)
        {
            return;
        }
        if (const Level::LevelObject* selected = level->FindObjectByName(m_options.select))
        {
            m_application.GetContext().GetSelectionService().Select(selected->GetId());
        }
    }

    void StartupActions::Build()
    {
        if (Core::Result<void, EditorError> built = m_application.WriteGame(); !built)
        {
            Core::Log::Error(Text(EditorText::BuildFailed, built.GetError().GetText()));
            m_application.ReportFailure();
        }
        m_frameCapture.SetFrameLimit(1);
    }
}
