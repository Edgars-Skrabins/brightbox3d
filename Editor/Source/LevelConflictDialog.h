#pragma once

#include <cstdint>

namespace DeimosForge::Editor
{
    class EditorContext;

    enum class LevelConflictResponse
    {
        Ask,
        Report
    };

    enum class LevelVersion
    {
        Disk,
        Editor
    };

    class LevelConflictDialog
    {
    public:
        void Update(EditorContext& context, LevelConflictResponse response);
        void Draw(EditorContext& context);
        void Choose(EditorContext& context, LevelVersion version);
        bool IsAsking() const { return m_isAsking; }

    private:
        uint64_t m_checkedRevision = 0;
        bool m_isAsking = false;
    };
}
