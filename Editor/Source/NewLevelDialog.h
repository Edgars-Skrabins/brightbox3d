#pragma once

#include <string>

namespace BrightBox3D::Editor
{
    class EditorApplication;

    class NewLevelDialog
    {
    public:
        void Open();
        void Draw(EditorApplication& application);

    private:
        std::string m_name;
        bool m_openRequested = false;
    };
}
