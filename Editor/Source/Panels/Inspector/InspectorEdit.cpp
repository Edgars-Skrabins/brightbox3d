#include "Panels/Inspector/InspectorEdit.h"

#include <imgui_internal.h>

namespace DeimosForge::Editor
{
    bool InspectorEdit::NeedsSnapshot(const Core::Guid& target, uint64_t revision)
    {
        if (m_target == target && (ImGui::IsAnyItemActive() || m_inProgress || m_revision == revision))
        {
            return false;
        }
        m_target = target;
        m_revision = revision;
        m_before.SetNull();
        return true;
    }

    bool InspectorEdit::Finishes(bool changed)
    {
        ImGuiID item = ImGui::GetActiveID();
        if (m_inProgress && item == m_item)
        {
            return false;
        }
        if (!m_inProgress && (!changed || item != 0))
        {
            m_inProgress = changed;
            m_item = item;
            return false;
        }
        m_inProgress = false;
        Reset();
        return true;
    }

    std::optional<Core::Guid> InspectorEdit::TakeUnfinished()
    {
        if (!m_inProgress)
        {
            return std::nullopt;
        }
        Core::Guid target = m_target;
        m_inProgress = false;
        Reset();
        return target;
    }
}
