#pragma once

#include <filesystem>

namespace DeimosForge::Editor
{
    class EditorApplication;
    class ProjectSession;
    struct EditorOptions;

    class StartupActions
    {
    public:
        StartupActions(EditorApplication& application, const EditorOptions& options, ProjectSession& project);

        void Apply();
        void Run();
        bool IsPending() const { return m_isPending; }

    private:
        void CreateRequestedProject() const;
        bool ChangeRequestedProject() const;
        bool ListPackages(const std::filesystem::path& path) const;
        bool OpenRequestedProject();
        const std::filesystem::path& GetProjectPath() const;
        void SelectRequestedObject() const;
        bool HasUsableGameCode() const;
        void Build() const;

        EditorApplication& m_application;
        const EditorOptions& m_options;
        ProjectSession& m_project;
        bool m_isPending = false;
    };
}
