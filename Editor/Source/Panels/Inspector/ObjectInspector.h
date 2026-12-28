#pragma once

#include "Core/Guid.h"
#include "Panels/Inspector/ComponentInspector.h"
#include "Panels/Inspector/InspectorEdit.h"
#include "Serialization/Json.h"

#include <cstdint>

namespace BrightBox3D::Level
{
    class LevelObject;
}

namespace BrightBox3D::Editor
{
    class EditorApplication;

    class ObjectInspector
    {
    public:
        explicit ObjectInspector(EditorApplication& application);

        void Draw(Level::LevelObject& object);
        void FinishEdit();

    private:
        void RefreshSnapshot(Level::LevelObject& object);
        bool DrawHeader(Level::LevelObject& object);
        bool DrawLinkBar(Level::LevelObject& object);
        void DrawKeepChanges(Level::LevelObject& object);
        bool DrawObjectProperties(Level::LevelObject& object);
        bool DrawComponents(Level::LevelObject& object, ComponentEditing editing);
        void TrackEdit(Level::LevelObject& object, bool changed);

        EditorApplication& m_application;
        ComponentInspector m_components;
        InspectorEdit m_edit;
    };
}
