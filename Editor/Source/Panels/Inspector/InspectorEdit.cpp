#include "Panels/Inspector/InspectorEdit.h"

#include <imgui.h>

namespace BrightBox3D::Editor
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
        if (ImGui::IsAnyItemActive())
        {
            m_inProgress |= changed;
            return false;
        }
        if (!changed && !m_inProgress)
        {
            return false;
        }
        m_inProgress = false;
        Reset();
        return true;
    }
}
