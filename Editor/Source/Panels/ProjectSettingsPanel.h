#pragma once

#include "Panels/ProjectSettings/PackagesSection.h"

namespace DeimosForge::Editor
{
    class EditorApplication;

    class ProjectSettingsPanel
    {
    public:
        explicit ProjectSettingsPanel(EditorApplication& application);
        void Draw();
        void Open() { m_open = true; }

    private:
        bool DrawWindow();
        bool DrawSortingLayers();

        EditorApplication& m_application;
        PackagesSection m_packages;
        bool m_open = false;
    };
}
