#pragma once

#include <functional>

namespace BrightBox3D::Editor
{
    class EditorContext;

    class GameFaultDialog
    {
    public:
        void Open() { m_openRequested = true; }
        void Draw(EditorContext& context, const std::function<void()>& close);

    private:
        bool m_openRequested = false;
    };
}
