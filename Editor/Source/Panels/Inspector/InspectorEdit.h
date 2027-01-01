#pragma once

#include "Core/Guid.h"
#include "Serialization/Json.h"

#include <imgui.h>

#include <cstdint>
#include <optional>

namespace DeimosForge::Editor
{
    class InspectorEdit
    {
    public:
        bool NeedsSnapshot(const Core::Guid& target, uint64_t revision);
        bool Finishes(bool changed);
        std::optional<Core::Guid> TakeUnfinished();
        void Reset() { m_target = {}; }
        Serialization::JsonDocument& GetBefore() { return m_before; }

    private:
        Core::Guid m_target;
        uint64_t m_revision = 0;
        Serialization::JsonDocument m_before;
        bool m_inProgress = false;
        ImGuiID m_item = 0;
    };
}
