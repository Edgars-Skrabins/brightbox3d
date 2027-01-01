#pragma once

#include "Framework/LevelGameplaySettings.h"
#include "Panels/Inspector/InspectorEdit.h"
#include "Serialization/Json.h"
#include "ValueDrawers.h"

namespace DeimosForge::Level
{
    class Level;
    class LevelCollection;
}

namespace DeimosForge::Editor
{
    class EditorContext;

    class LevelInspector
    {
    public:
        explicit LevelInspector(EditorContext& context) : m_context(context) {}

        void DrawLevel();
        void DrawCollection(Level::LevelCollection* collection);
        void FinishEdit();
        static bool DrawGameplaySettings(Serialization::JsonDocument& levelSettings, Framework::GameplaySlot slot, FieldAccess access);

    private:
        void DrawCollectionList(Level::Level& level);

        EditorContext& m_context;
        InspectorEdit m_edit;
    };
}
