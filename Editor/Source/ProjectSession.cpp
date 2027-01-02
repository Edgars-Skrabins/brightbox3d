#include "ProjectSession.h"

#include "Core/Log.h"
#include "EditorApplication.h"
#include "EditorText.h"
#include "HotReload.h"
#include "PanelHost.h"
#include "TexturePreviews.h"
#include "Thumbnails.h"
#include "UserSettings.h"

#include <optional>

namespace DeimosForge::Editor
{
    ProjectSession::ProjectSession(EditorApplication& application, PanelHost& panels) : m_application(application), m_panels(panels)
    {
        m_recentProjects.Load(UserSettings::Directory() / RecentProjects::FileName);
    }

    bool ProjectSession::Open(const std::filesystem::path& path)
    {
        ProjectService& projects = m_application.GetContext().GetProjectService();
        if (projects.HasProject())
        {
            Close();
        }
        if (Core::Result<void> opened = projects.OpenProject(path); !opened)
        {
            ReportOpenFailure(path, opened.GetError());
            return false;
        }
        const Runtime::Project& project = projects.GetProject();
        AddRecentProject(project.GetRoot());
        m_panels.ApplyProjectKind(project.GetKind());
        m_fileChanges.Watch(project);
        m_application.GetHotReload()->OnProjectOpened();
        m_launcher.ClearError();
        Core::Log::Info(Text(EditorText::OpenedProject, project.GetName()));
        return true;
    }

    void ProjectSession::Close()
    {
        m_application.GetHotReload()->OnProjectClosed();
        m_fileChanges.Stop();
        m_application.GetThumbnails().Clear();
        m_application.GetTexturePreviews().Clear();
        m_application.GetResources().Clear();
        m_application.GetContext().GetProjectService().CloseProject();
    }

    void ProjectSession::Reopen()
    {
        std::filesystem::path root = m_application.GetContext().GetProjectService().GetProject().GetRoot();
        Open(root);
    }

    void ProjectSession::ProcessFileChanges()
    {
        EditorContext& context = m_application.GetContext();
        m_fileChanges.Process(context.GetProjectService(), *m_application.GetHotReload(), context.GetScriptLibrary());
    }

    void ProjectSession::DrawLauncher()
    {
        if (std::optional<std::filesystem::path> project = m_launcher.Draw())
        {
            Open(*project);
        }
        if (std::optional<std::filesystem::path> upgraded = m_upgradeDialog.Draw())
        {
            Open(*upgraded);
        }
    }

    void ProjectSession::ReportOpenFailure(const std::filesystem::path& path, const Core::Error& error)
    {
        Core::Result<Runtime::ProjectVersionStatus> status = Runtime::ProjectUpgrade::Inspect(path);
        if (status && (status->compatibility == Runtime::ProjectCompatibility::Older || status->compatibility == Runtime::ProjectCompatibility::Interrupted))
        {
            m_upgradeDialog.Open(path, *status);
        }
        else
        {
            m_launcher.SetError(error.GetText());
        }
        Core::Log::Error(Text(EditorText::OpenProjectFailed, error.GetText()));
    }

    void ProjectSession::AddRecentProject(const std::filesystem::path& path)
    {
        m_recentProjects.Add(path);
        m_recentProjects.Save(UserSettings::Directory() / RecentProjects::FileName);
    }
}
