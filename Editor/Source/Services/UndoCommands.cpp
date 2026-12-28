#include "Services/UndoCommands.h"

#include "Assets/AssetDatabase.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "EditorContext.h"

namespace BrightBox3D::Editor
{
    ObjectLocation LocateObject(EditorContext& context, const Level::LevelObject& object, LocationSnapshot snapshot)
    {
        ObjectLocation location;
        location.id = object.GetId();
        location.parent = object.GetParent() ? object.GetParent()->GetId() : Core::Guid{};
        location.collection = context.GetLevelService().GetCollectionIndex(object.GetCollection());
        location.sibling = object.GetSiblingIndex();
        if (snapshot == LocationSnapshot::Capture)
        {
            location.snapshot = std::make_shared<Serialization::JsonDocument>();
            ObjectEditService::Snapshot(object, *location.snapshot);
        }
        return location;
    }

    ObjectChangeCommand::ObjectChangeCommand(std::string name, ObjectLocation location, std::shared_ptr<Serialization::JsonDocument> before, std::shared_ptr<Serialization::JsonDocument> after)
        : m_name(std::move(name)), m_location(std::move(location)), m_before(std::move(before)), m_after(std::move(after))
    {
    }

    void ObjectChangeCommand::Apply(EditorContext& context, const Serialization::JsonValue& state)
    {
        Level::Level* level = context.GetLevelService().GetEditLevel();
        Level::LevelObject* existing = level ? level->FindObject(m_location.id) : nullptr;
        Core::Guid parent = m_location.parent;
        std::optional<size_t> collection = m_location.collection;
        size_t sibling = m_location.sibling;
        if (existing)
        {
            parent = existing->GetParent() ? existing->GetParent()->GetId() : Core::Guid{};
            collection = context.GetLevelService().GetCollectionIndex(existing->GetCollection());
            sibling = existing->GetSiblingIndex();
        }
        context.GetObjectEditService().RestoreSnapshot(state, parent, collection, sibling);
    }

    ApplyOverridesCommand::ApplyOverridesCommand(const Core::Guid& asset, std::string before, std::string after, std::unique_ptr<ObjectChangeCommand> instance)
        : m_asset(asset), m_before(std::move(before)), m_after(std::move(after)), m_instance(std::move(instance))
    {
    }

    void ApplyOverridesCommand::Undo(EditorContext& context)
    {
        if (ReplaceSource(m_after, m_before) && m_instance)
        {
            m_instance->Undo(context);
        }
    }

    void ApplyOverridesCommand::Redo(EditorContext& context)
    {
        if (ReplaceSource(m_before, m_after) && m_instance)
        {
            m_instance->Redo(context);
        }
    }

    bool ApplyOverridesCommand::ReplaceSource(const std::string& expected, const std::string& content) const
    {
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        const Assets::AssetRecord* record = database.FindRecord(m_asset);
        if (!record || Core::FileSystem::ReadText(database.GetAbsolutePath(*record)) != expected)
        {
            Core::Log::Warning(Text(EditorText::AssetChangedSinceApply, record ? record->name : m_asset.ToString()));
            return false;
        }
        return database.WriteSourceFile(m_asset, content);
    }

    void ExistenceCommand::Remove(EditorContext& context)
    {
        Level::Level* level = context.GetLevelService().GetEditLevel();
        for (auto it = m_objects.rbegin(); it != m_objects.rend(); ++it)
        {
            if (Level::LevelObject* object = level->FindObject(it->id))
            {
                context.GetLevelService().MarkDirty(*object);
                level->DestroyObjectImmediate(object);
            }
        }
        context.GetSelectionService().ClearSelection();
        context.GetLevelService().BumpLevelRevision();
    }

    void ExistenceCommand::Restore(EditorContext& context)
    {
        context.GetSelectionService().ClearSelection();
        for (const ObjectLocation& location : m_objects)
        {
            if (Level::LevelObject* object = context.GetObjectEditService().RestoreSnapshot(*location.snapshot, location.parent, location.collection, location.sibling))
            {
                context.GetSelectionService().Select(object->GetId(), SelectionMode::Toggle);
            }
        }
        context.GetLevelService().BumpLevelRevision();
    }

    void ReparentCommand::Apply(EditorContext& context, const ObjectLocation& location)
    {
        LevelService& levels = context.GetLevelService();
        Level::Level* level = levels.GetEditLevel();
        Level::LevelObject* object = level->FindObject(m_id);
        if (!object)
        {
            return;
        }
        levels.MarkDirty(*object);
        Level::LevelObject* parent = location.parent.IsValid() ? level->FindObject(location.parent) : nullptr;
        if (parent)
        {
            object->SetParent(parent, Level::ParentTransform::KeepWorld, location.sibling);
        }
        else
        {
            object->SetParent(nullptr, Level::ParentTransform::KeepWorld);
            level->SetRootCollection(*object, levels.GetCollectionByIndex(location.collection), location.sibling);
        }
        levels.MarkDirty(*object);
        levels.BumpLevelRevision();
    }
}
