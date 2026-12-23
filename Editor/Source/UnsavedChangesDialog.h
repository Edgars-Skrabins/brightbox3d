#pragma once

#include <functional>

namespace BrightBox3D::Editor
{
    class EditorContext;

    enum class UnsavedChangesChoice
    {
        Save,
        Discard,
        Cancel
    };

    class UnsavedChangesDialog
    {
    public:
        void Request(std::function<void()> action);
        void Update(EditorContext& context);
        void Draw();
        void Choose(UnsavedChangesChoice choice);
        bool IsAsking() const { return m_stage == Stage::Asking; }

    private:
        enum class Stage
        {
            Idle,
            Requested,
            Asking,
            Saving,
            Discarding
        };

        void Run();

        std::function<void()> m_action;
        Stage m_stage = Stage::Idle;
        bool m_openRequested = false;
    };
}
