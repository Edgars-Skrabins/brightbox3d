#pragma once

#include "EditorCommandLine.h"

namespace BrightBox3D::Editor
{
    class EditorApplication;
    class FrameCapture;
    class ProjectSession;

    class StartupActions
    {
    public:
        StartupActions(EditorApplication& application, ProjectSession& project, FrameCapture& frameCapture);

        void Apply(const EditorOptions& options);
        void Run();

    private:
        void CreateRequestedProject() const;
        void SelectRequestedObject() const;
        void Build();

        EditorApplication& m_application;
        ProjectSession& m_project;
        FrameCapture& m_frameCapture;
        EditorOptions m_options;
        bool m_isPending = false;
    };
}
