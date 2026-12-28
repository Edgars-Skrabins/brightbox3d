#include "Services/LevelCommands.h"

#include "Core/Log.h"
#include "EditorContext.h"
#include "Level/LevelSerializer.h"

namespace BrightBox3D::Editor
{
    void LevelSettingsCommand::Apply(EditorContext& context, const Serialization::JsonValue& settings)
    {
        LevelService& levels = context.GetLevelService();
        Level::Level& level = *levels.GetEditLevel();
        level.GetSettings().CopyFrom(settings, level.GetSettings().GetAllocator());
        levels.MarkDirty(level.GetDefaultCollection());
    }

    bool CollectionExistenceCommand::SaveUnsaved(Level::LevelCollection& collection)
    {
        return !collection.IsDirty() || collection.IsUnreadable() || Level::LevelSerializer::SaveCollection(collection);
    }

    void CollectionExistenceCommand::Remove(EditorContext& context)
    {
        LevelService& levels = context.GetLevelService();
        Level::Level& level = *levels.GetEditLevel();
        Level::LevelCollection& collection = *level.GetCollections()[m_index];
        if (m_change == ExistenceChange::Deleted && !SaveUnsaved(collection))
        {
            Core::Log::Error(Text(EditorText::SaveLevelObjectFailed, collection.GetName()));
        }
        m_removed.name = collection.GetName();
        m_removed.asset = collection.GetAsset();
        m_removed.content = collection.GetContent();
        m_removed.isDirty = collection.IsDirty();
        m_removed.document = Serialization::JsonDocument();
        Level::LevelSerializer::WriteCollection(collection, m_removed.document, m_removed.document.GetAllocator());
        level.RemoveCollection(&collection);
        SelectionService& selection = context.GetSelectionService();
        if (selection.GetFocus() != SelectionFocus::Level)
        {
            selection.SelectCollection(nullptr);
        }
        levels.MarkDirty(level.GetDefaultCollection());
        levels.BumpLevelRevision();
    }

    void CollectionExistenceCommand::Restore(EditorContext& context)
    {
        LevelService& levels = context.GetLevelService();
        Level::Level& level = *levels.GetEditLevel();
        Level::LevelCollection* collection = level.AddCollection(m_removed.name, m_removed.asset, m_index);
        Level::LevelSerializer::ReadCollection(level, *collection, m_removed.document);
        collection->SetContent(m_removed.content);
        collection->SetDirty(m_removed.isDirty);
        SelectionService& selection = context.GetSelectionService();
        if (selection.GetFocus() != SelectionFocus::Level)
        {
            selection.SelectCollection(collection);
        }
        levels.MarkDirty(level.GetDefaultCollection());
        levels.BumpLevelRevision();
    }

    void CollectionRenameCommand::Apply(EditorContext& context, const std::string& name)
    {
        LevelService& levels = context.GetLevelService();
        Level::LevelCollection* collection = levels.GetEditLevel()->GetCollections()[m_index].get();
        collection->SetName(name);
        levels.MarkDirty(collection);
    }
}
