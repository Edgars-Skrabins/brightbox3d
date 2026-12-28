#pragma once

#include "Core/Guid.h"

#include <string>

namespace BrightBox3D::Level
{
    class Level;
    class LevelCollection;
}

namespace BrightBox3D::Editor
{
    class EditorContext;

    class CollectionEditService
    {
    public:
        explicit CollectionEditService(EditorContext& context) : m_context(context) {}

        Level::LevelCollection* Create();
        Level::LevelCollection* AddExisting(const Core::Guid& asset);
        void Rename(Level::LevelCollection& collection, const std::string& name);
        bool Remove(Level::LevelCollection& collection);

    private:
        Level::Level* GetEditableLevel() const;
        void RecordAdded(Level::LevelCollection& collection);

        EditorContext& m_context;
    };
}
