#pragma once

#include "Core/Guid.h"
#include "EditorCamera.h"
#include "Math/Matrix4.h"
#include "Serialization/Json.h"

namespace DeimosForge::Level
{
    class LevelObject;
}

namespace DeimosForge::Editor
{
    class EditorContext;

    enum class GizmoOperation
    {
        Translate,
        Rotate,
        Scale
    };

    struct GizmoSettings
    {
        GizmoOperation operation = GizmoOperation::Translate;
        bool local = false;
        bool snapping = false;
    };

    struct GizmoView
    {
        Math::Matrix4 view;
        Math::Matrix4 projection;
        EditorCameraMode mode = EditorCameraMode::Free;
        EditorCameraViewport viewport;
    };

    class GizmoEdit
    {
    public:
        bool IsActive() const { return m_isActive; }
        bool IsEditing(const Level::LevelObject* object) const;
        void Draw(EditorContext& context, Level::LevelObject* object, const GizmoView& view, const GizmoSettings& settings);
        void Begin(const Level::LevelObject& object, GizmoOperation operation);
        void Finish(EditorContext& context);

    private:
        void Manipulate(EditorContext& context, Level::LevelObject* object, const GizmoView& view, const GizmoSettings& settings);

        bool m_isActive = false;
        GizmoOperation m_operation = GizmoOperation::Translate;
        Core::Guid m_object;
        Serialization::JsonDocument m_before;
    };
}
