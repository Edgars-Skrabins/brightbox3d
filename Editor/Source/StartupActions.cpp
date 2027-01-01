#include "StartupActions.h"

#include "Core/Log.h"
#include "EditorApplication.h"
#include "EditorCommandLine.h"
#include "EditorText.h"
#include "HotReload.h"
#include "ProjectSession.h"
#include "Runtime/GameSources.h"
#include "Runtime/Project.h"

namespace DeimosForge::Editor
{
    StartupActions::StartupActions(EditorApplication& application, const EditorOptions& options, ProjectSession& project) : m_application(application), m_options(options), m_project(project)
    {
    }

    void StartupActions::Apply()
    {
        CreateRequestedProject();
        if (!OpenRequestedProject())
        {
            if (IsAutomated(m_options))
            {
                m_application.Close();
            }
            return;
        }
        SelectRequestedObject();
        m_isPending = IsAutomated(m_options) || m_options.play;
    }

    void StartupActions::Run()
    {
        if (!m_isPending || m_application.GetHotReload()->IsCompiling())
        {
            return;
        }
        m_isPending = false;
        if (m_options.build)
        {
            Build();
        }
        if (!HasUsableGameCode())
        {
            Core::Log::Error(Text(EditorText::NothingRunWithoutScripts));
            if (IsAutomated(m_options))
            {
                m_application.Close();
            }
            return;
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

    bool StartupActions::OpenRequestedProject()
    {
        const std::filesystem::path& path = m_options.createProject.empty() ? m_options.project : m_options.createProject;
        if (path.empty())
        {
            bool needsProject = m_options.compile || m_options.build || m_options.play;
            if (needsProject)
            {
                Core::Log::Error(Text(EditorText::NoProjectToRun));
            }
            return !needsProject;
        }
        if (!m_project.Open(path))
        {
            return false;
        }
        EditorContext& context = m_application.GetContext();
        const Runtime::Project& project = context.GetProjectService().GetProject();
        m_application.GetReport().SetProject(project.GetName(), project.GetRoot());
        if (context.GetLevelService().IsStartupLevelMissing())
        {
            Core::Log::Write(IsAutomated(m_options) ? Core::LogLevel::Error : Core::LogLevel::Warning, Text(EditorText::StartupLevelMissing));
        }
        return true;
    }

    void StartupActions::SelectRequestedObject() const
    {
        if (m_options.select.empty())
        {
            return;
        }
        EditorContext& context = m_application.GetContext();
        const Level::Level* level = context.GetLevelService().GetEditLevel();
        const Level::LevelObject* selected = level ? level->FindObjectByName(m_options.select) : nullptr;
        if (!selected)
        {
            Core::Log::Error(Text(EditorText::SelectedObjectMissing, m_options.select));
            return;
        }
        context.GetSelectionService().Select(selected->GetId());
    }

    bool StartupActions::HasUsableGameCode() const
    {
        const Runtime::Project& project = m_application.GetContext().GetProjectService().GetProject();
        return !Runtime::GameSources::HasSources(project) || m_application.GetHotReload()->GetState() == CompileState::Succeeded;
    }

    void StartupActions::Build() const
    {
        if (Core::Result<void, EditorError> built = m_application.WriteGame(); !built)
        {
            Core::Log::Error(Text(EditorText::BuildFailed, built.GetError().GetText()));
        }
    }
}
