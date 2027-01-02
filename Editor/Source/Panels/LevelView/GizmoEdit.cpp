#include "Panels/LevelView/GizmoEdit.h"

#include "EditorContext.h"
#include "EditorText.h"

#include <imgui.h>
#include <ImGuizmo.h>

namespace DeimosForge::Editor
{
    namespace
    {
        struct GizmoMode
        {
            ImGuizmo::OPERATION operation;
            ImGuizmo::OPERATION flatOperation;
            float snap;
        };

        const GizmoMode GizmoModes[] = {
            { ImGuizmo::TRANSLATE, ImGuizmo::TRANSLATE_X | ImGuizmo::TRANSLATE_Y, 0.5f },
            { ImGuizmo::ROTATE, ImGuizmo::ROTATE_Z, 15.0f },
            { ImGuizmo::SCALE, ImGuizmo::SCALE_X | ImGuizmo::SCALE_Y, 0.1f }
        };

        void CancelDrag()
        {
            ImGuizmo::Enable(false);
            ImGuizmo::Enable(true);
        }
    }

    bool GizmoEdit::IsEditing(const Level::LevelObject* object) const
    {
        return m_isActive && object && object->GetId() == m_object;
    }

    void GizmoEdit::Draw(EditorContext& context, Level::LevelObject* object, const GizmoView& view, const GizmoSettings& settings)
    {
        ImGuizmo::PushID(this);
        Manipulate(context, object, view, settings);
        ImGuizmo::PopID();
    }

    void GizmoEdit::Manipulate(EditorContext& context, Level::LevelObject* object, const GizmoView& view, const GizmoSettings& settings)
    {
        ImGuizmo::SetOrthographic(view.mode == EditorCameraMode::Flat);
        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(view.viewport.origin.x, view.viewport.origin.y, view.viewport.size.x, view.viewport.size.y);
        if (m_isActive && !IsEditing(object))
        {
            CancelDrag();
            Finish(context);
        }
        if (!object)
        {
            return;
        }
        GizmoOperation selected = m_isActive ? m_operation : settings.operation;
        const GizmoMode& gizmo = GizmoModes[static_cast<size_t>(selected)];
        ImGuizmo::OPERATION operation = view.mode == EditorCameraMode::Flat ? gizmo.flatOperation : gizmo.operation;
        ImGuizmo::MODE mode = settings.local || selected == GizmoOperation::Scale ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
        Math::Matrix4 world = object->GetTransform().GetWorldMatrix();
        float snapValues[3] = { gizmo.snap, gizmo.snap, gizmo.snap };
        bool snap = settings.snapping != ImGui::GetIO().KeyCtrl;
        bool changed = ImGuizmo::Manipulate(view.view.Data(), view.projection.Data(), operation, mode, &world.m[0][0], nullptr, snap ? snapValues : nullptr);
        bool using_ = ImGuizmo::IsUsing();
        if (using_ && !m_isActive)
        {
            Begin(*object, selected);
        }
        if (changed)
        {
            object->GetTransform().SetWorldMatrix(world);
        }
        if (!using_)
        {
            Finish(context);
        }
    }

    void GizmoEdit::Begin(const Level::LevelObject& object, GizmoOperation operation)
    {
        m_isActive = true;
        m_operation = operation;
        m_object = object.GetId();
        m_before.SetNull();
        ObjectEditService::Snapshot(object, m_before);
    }

    void GizmoEdit::Finish(EditorContext& context)
    {
        if (!m_isActive)
        {
            return;
        }
        m_isActive = false;
        if (!context.GetLevelService().IsPlaying())
        {
            context.GetUndoService().RecordObjectChange(m_object, m_before, Text(EditorText::UndoTransform));
        }
    }
}
