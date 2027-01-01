#pragma once

#include <string>

namespace DeimosForge::Editor
{
    class EditorApplication;
    class PanelHost;

    class EditorDockSpace
    {
    public:
        EditorDockSpace(EditorApplication& application, PanelHost& panels);

        void Draw();
        void RequestReset() { m_resetRequested = true; }
        void RequestPanel(const std::string& windowId) { m_requestedPanel = windowId; }

    private:
        void DrawToolbar(float height);
        void DrawDockHost(float top, float bottom);
        void DrawStatusBar(float height);
        void AddRequestedPanel();

        EditorApplication& m_application;
        PanelHost& m_panels;
        std::string m_requestedPanel;
        bool m_resetRequested = false;
    };
}
