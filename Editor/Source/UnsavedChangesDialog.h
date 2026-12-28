#pragma once

#include <functional>
#include <string>

namespace BrightBox3D::Editor
{
    class EditorContext;
    class LevelService;

    enum class UnsavedChangesScope
    {
        Everything,
        EditedLevelObject
    };

    enum class UnsavedChangesChoice
    {
        Save,
        Discard,
        Cancel
    };

    class UnsavedChangesDialog
    {
    public:
        void Request(std::function<void()> action, UnsavedChangesScope scope = UnsavedChangesScope::Everything);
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
        bool HasUnsavedChanges(const LevelService& levels) const;
        bool Save(LevelService& levels) const;
        std::string MakeQuestion(const LevelService& levels) const;

        std::function<void()> m_action;
        UnsavedChangesScope m_scope = UnsavedChangesScope::Everything;
        std::string m_question;
        Stage m_stage = Stage::Idle;
        bool m_openRequested = false;
    };
}
