#pragma once

#include "Core/Guid.h"
#include "Serialization/Json.h"

namespace DeimosForge::Level
{
    class LevelObject;
}

namespace DeimosForge::Editor
{
    class EditorContext;

    class GizmoEdit
    {
    public:
        bool IsActive() const { return m_isActive; }
        bool IsEditing(const Level::LevelObject* object) const;
        void Begin(const Level::LevelObject& object);
        void Finish(EditorContext& context);

    private:
        bool m_isActive = false;
        Core::Guid m_object;
        Serialization::JsonDocument m_before;
    };
}
