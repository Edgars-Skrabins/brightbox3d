#include "Services/CollectionEditService.h"

#include "Assets/AssetType.h"
#include "Core/Log.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Level/LevelSerializer.h"
#include "Services/LevelCommands.h"

namespace BrightBox3D::Editor
{
    Level::Level* CollectionEditService::GetEditableLevel() const
    {
        bool isEditable = !m_context.GetLevelService().IsPlaying() && !m_context.GetLevelObjectEditService().IsEditingLevelObject();
        return isEditable ? m_context.GetLevelService().GetEditLevel() : nullptr;
    }

    void CollectionEditService::RecordAdded(Level::LevelCollection& collection)
    {
        LevelService& levels = m_context.GetLevelService();
        std::string name = Text(EditorText::UndoAddCollection, Assets::AssetTypeName(Assets::AssetType::LevelCollection));
        m_context.GetUndoService().GetUndo().Push(std::make_unique<CollectionExistenceCommand>(name, *levels.GetCollectionIndex(&collection), ExistenceChange::Created));
        levels.MarkDirty(levels.GetEditLevel()->GetDefaultCollection());
        levels.BumpLevelRevision();
    }

    Level::LevelCollection* CollectionEditService::Create()
    {
        Level::Level* level = GetEditableLevel();
        if (!level)
        {
            return nullptr;
        }
        Level::LevelCollection* created = level->AddCollection(Text(EditorText::DefaultCollectionName, level->GetCollections().size() + 1));
        Level::LevelSerializer::SaveCollection(*created);
        RecordAdded(*created);
        return created;
    }

    Level::LevelCollection* CollectionEditService::AddExisting(const Core::Guid& asset)
    {
        Level::Level* level = GetEditableLevel();
        if (!level || level->FindCollection(asset))
        {
            return nullptr;
        }
        Level::LevelCollection* loaded = nullptr;
        Level::LevelSerializer::LoadCollectionInto(*level, asset, &loaded);
        if (loaded)
        {
            RecordAdded(*loaded);
        }
        return loaded;
    }

    void CollectionEditService::Rename(Level::LevelCollection& collection, const std::string& name)
    {
        std::optional<size_t> index = m_context.GetLevelService().GetCollectionIndex(&collection);
        if (!GetEditableLevel() || !index || collection.GetName() == name)
        {
            return;
        }
        auto command = std::make_unique<CollectionRenameCommand>(*index, collection.GetName(), name);
        command->Redo(m_context);
        m_context.GetUndoService().GetUndo().Push(std::move(command));
    }

    bool CollectionEditService::Remove(Level::LevelCollection& collection)
    {
        Level::Level* level = GetEditableLevel();
        std::optional<size_t> index = m_context.GetLevelService().GetCollectionIndex(&collection);
        if (!level || !index || level->GetCollections().size() <= 1)
        {
            return false;
        }
        if (collection.IsDirty() && !collection.IsUnreadable() && !Level::LevelSerializer::SaveCollection(collection))
        {
            Core::Log::Error(Text(EditorText::SaveLevelObjectFailed, collection.GetName()));
            return false;
        }
        auto command = std::make_unique<CollectionExistenceCommand>(Text(EditorText::RemoveFromLevel), *index, ExistenceChange::Deleted);
        command->Redo(m_context);
        m_context.GetUndoService().GetUndo().Push(std::move(command));
        return true;
    }
}
