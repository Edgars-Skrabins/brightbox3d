#pragma once

#include "FileChangeRouter.h"
#include "ProjectLauncher.h"
#include "ProjectUpgradeDialog.h"
#include "RecentProjects.h"

#include <filesystem>

namespace DeimosForge::Editor
{
    class EditorApplication;
    class PanelHost;

    class ProjectSession
    {
    public:
        ProjectSession(EditorApplication& application, PanelHost& panels);

        bool Open(const std::filesystem::path& path);
        void Close();
        void Reopen();
        void ProcessFileChanges();
        void DrawLauncher();

    private:
        void ReportOpenFailure(const std::filesystem::path& path, const Core::Error& error);
        void AddRecentProject(const std::filesystem::path& path);

        EditorApplication& m_application;
        PanelHost& m_panels;
        FileChangeRouter m_fileChanges;
        RecentProjects m_recentProjects;
        ProjectLauncher m_launcher{ m_recentProjects };
        ProjectUpgradeDialog m_upgradeDialog;
    };
}
