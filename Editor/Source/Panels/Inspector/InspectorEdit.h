#pragma once

#include "Core/Guid.h"
#include "Serialization/Json.h"

#include <cstdint>

namespace BrightBox3D::Editor
{
    class InspectorEdit
    {
    public:
        bool NeedsSnapshot(const Core::Guid& target, uint64_t revision);
        bool Finishes(bool changed);
        void Reset() { m_target = {}; }
        Serialization::JsonDocument& GetBefore() { return m_before; }

    private:
        Core::Guid m_target;
        uint64_t m_revision = 0;
        Serialization::JsonDocument m_before;
        bool m_inProgress = false;
    };
}
