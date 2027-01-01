#include "EditorContext.h"

namespace DeimosForge::Editor
{
    EditorContext::EditorContext()
        : m_project(*this), m_levels(*this), m_selection(*this), m_undo(*this), m_levelObjectEditing(*this), m_assetCreation(*this), m_objectEditing(*this), m_collectionEditing(*this), m_recovery(*this)
    {
    }

    EditorContext::~EditorContext()
    {
        m_project.CloseProject();
    }
}
