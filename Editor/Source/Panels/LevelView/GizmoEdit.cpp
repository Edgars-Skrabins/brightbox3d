#include "Panels/LevelView/GizmoEdit.h"

#include "EditorContext.h"
#include "EditorText.h"

namespace DeimosForge::Editor
{
    bool GizmoEdit::IsEditing(const Level::LevelObject* object) const
    {
        return m_isActive && object && object->GetId() == m_object;
    }

    void GizmoEdit::Begin(const Level::LevelObject& object)
    {
        m_isActive = true;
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
