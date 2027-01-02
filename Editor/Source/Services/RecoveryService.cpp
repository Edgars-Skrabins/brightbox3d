#include "Services/RecoveryService.h"

#include "Assets/AssetDatabase.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "EditorContext.h"
#include "Level/LevelSerializer.h"
#include "Runtime/ProjectLayout.h"

namespace DeimosForge::Editor
{
    using Serialization::FindMember;
    using Serialization::GetBool;
    using Serialization::GetString;
    using Serialization::JsonDocument;
    using Serialization::JsonValue;
    using Serialization::MakeString;

    namespace
    {
        constexpr const char* RecoveryFileName = "Recovery.json";
        constexpr const char* LevelNameKey = "levelName";
        constexpr const char* LevelAssetKey = "levelAsset";
        constexpr const char* SettingsKey = "settings";
        constexpr const char* CollectionsKey = "collections";
        constexpr const char* NameKey = "name";
        constexpr const char* AssetKey = "asset";
        constexpr const char* DirtyKey = "dirty";
        constexpr const char* UnreadableKey = "unreadable";
        constexpr const char* DocumentKey = "document";
        constexpr const char* EditedObjectKey = "editedObject";
        constexpr const char* FileTimeKey = "fileTime";
        constexpr const char* FileSizeKey = "fileSize";

        void WriteFileStamp(const Level::Level& level, const Core::Guid& asset, JsonValue& entry, Serialization::JsonAllocator& allocator)
        {
            Assets::FileStamp stamp = level.GetFileStamps().Get(asset);
            entry.AddMember(JsonValue(FileTimeKey, allocator), JsonValue(stamp.time), allocator);
            entry.AddMember(JsonValue(FileSizeKey, allocator), JsonValue(stamp.size), allocator);
        }

        void ReadFileStamp(Level::Level& level, const Core::Guid& asset, const JsonValue& entry)
        {
            const JsonValue* time = FindMember(entry, FileTimeKey);
            const JsonValue* size = FindMember(entry, FileSizeKey);
            if (time && time->IsInt64() && size && size->IsUint64())
            {
                level.GetFileStamps().Set(asset, { time->GetInt64(), size->GetUint64() });
            }
        }

        JsonValue WriteRecoveredCollection(const Level::LevelCollection& collection, Serialization::JsonAllocator& allocator)
        {
            JsonValue entry(rapidjson::kObjectType);
            entry.AddMember(JsonValue(NameKey, allocator), MakeString(collection.GetName(), allocator), allocator);
            entry.AddMember(JsonValue(AssetKey, allocator), MakeString(collection.GetAsset().ToString(), allocator), allocator);
            WriteFileStamp(collection.GetLevel(), collection.GetAsset(), entry, allocator);
            entry.AddMember(JsonValue(DirtyKey, allocator), JsonValue(collection.IsDirty()), allocator);
            entry.AddMember(JsonValue(UnreadableKey, allocator), JsonValue(collection.IsUnreadable()), allocator);
            JsonValue content;
            Level::LevelSerializer::WriteCollection(collection, content, allocator);
            entry.AddMember(JsonValue(DocumentKey, allocator), content, allocator);
            return entry;
        }

        void ReadRecoveredCollection(Level::Level& level, const JsonValue& entry)
        {
            Level::LevelCollection* collection = level.AddCollection(GetString(entry, NameKey), Core::Guid::Parse(GetString(entry, AssetKey)));
            ReadFileStamp(level, collection->GetAsset(), entry);
            if (GetBool(entry, UnreadableKey, false))
            {
                collection->SetContent(Level::CollectionContent::Unreadable);
            }
            if (const JsonValue* content = FindMember(entry, DocumentKey))
            {
                Level::LevelSerializer::ReadCollection(level, *collection, *content);
            }
            collection->SetDirty(GetBool(entry, DirtyKey, true));
        }

        Core::Guid FindOrCreateLevelAsset(const Level::Level& level, const Core::Guid& asset)
        {
            Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
            if (database.FindRecord(asset))
            {
                return asset;
            }
            JsonDocument document;
            Level::LevelSerializer::WriteLevel(level, document, document.GetAllocator());
            return database.CreateJsonAsset(database.MakeUniquePath(Runtime::ProjectLayout::LevelAssetPath(level.GetName())), document);
        }
    }

    std::filesystem::path RecoveryService::GetPath() const
    {
        return m_context.GetProjectService().GetProject().GetRecoveryDirectory() / RecoveryFileName;
    }

    const Level::Level* RecoveryService::GetRecoveredLevel() const
    {
        const LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
        return editing.IsEditingLevelObject() ? editing.GetStashedLevel() : m_context.GetLevelService().GetEditLevel();
    }

    void RecoveryService::OnProjectOpened()
    {
        std::error_code ignored;
        m_isPending = std::filesystem::exists(GetPath(), ignored);
    }

    void RecoveryService::OnProjectClosing()
    {
        if (!m_isPending)
        {
            RemoveFile();
        }
        m_isPending = false;
    }

    void RecoveryService::OnSaved()
    {
        if (!m_isPending && !m_context.GetLevelService().HasUnsavedChanges())
        {
            RemoveFile();
        }
    }

    void RecoveryService::RemoveFile()
    {
        if (m_context.GetProjectService().HasProject())
        {
            std::error_code ignored;
            std::filesystem::remove(GetPath(), ignored);
        }
    }

    void RecoveryService::Discard()
    {
        m_isPending = false;
        RemoveFile();
    }

    void RecoveryService::WriteEditedObject(JsonDocument& document) const
    {
        const LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
        const Level::LevelObject* root = editing.GetEditedRoot();
        const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecord(editing.GetEditedLevelObject());
        if (!root || !editing.IsDirty() || !record)
        {
            return;
        }
        auto& allocator = document.GetAllocator();
        JsonDocument object;
        Level::LevelSerializer::MakeLevelObjectDocument(*root, object, record->type);
        JsonValue content;
        content.CopyFrom(object, allocator);
        JsonValue entry(rapidjson::kObjectType);
        entry.AddMember(JsonValue(AssetKey, allocator), MakeString(record->guid.ToString(), allocator), allocator);
        entry.AddMember(JsonValue(DocumentKey, allocator), content, allocator);
        document.AddMember(JsonValue(EditedObjectKey, allocator), entry, allocator);
    }

    void RecoveryService::Write()
    {
        const Level::Level* level = GetRecoveredLevel();
        if (!m_context.GetProjectService().HasProject() || m_isPending || !level)
        {
            return;
        }
        if (!m_context.GetLevelService().HasUnsavedChanges())
        {
            RemoveFile();
            return;
        }
        JsonDocument document;
        document.SetObject();
        auto& allocator = document.GetAllocator();
        document.AddMember(JsonValue(LevelNameKey, allocator), MakeString(level->GetName(), allocator), allocator);
        document.AddMember(JsonValue(LevelAssetKey, allocator), MakeString(level->GetAsset().ToString(), allocator), allocator);
        WriteFileStamp(*level, level->GetAsset(), document, allocator);
        JsonValue settings;
        settings.CopyFrom(level->GetSettings(), allocator);
        document.AddMember(JsonValue(SettingsKey, allocator), settings, allocator);
        JsonValue collections(rapidjson::kArrayType);
        for (const auto& collection : level->GetCollections())
        {
            collections.PushBack(WriteRecoveredCollection(*collection, allocator), allocator);
        }
        document.AddMember(JsonValue(CollectionsKey, allocator), collections, allocator);
        WriteEditedObject(document);
        std::error_code ignored;
        std::filesystem::create_directories(GetPath().parent_path(), ignored);
        if (!Serialization::SaveJsonFile(GetPath(), document))
        {
            Core::Log::Warning(Text(EditorText::RecoveryWriteFailed));
        }
    }

    void RecoveryService::Update(float deltaTime)
    {
        m_timeSinceWrite += deltaTime;
        if (m_timeSinceWrite >= WriteInterval && !m_context.GetLevelService().IsPlaying())
        {
            m_timeSinceWrite = 0.0f;
            Write();
        }
    }

    void RecoveryService::KeepForNextSession()
    {
        Write();
        m_isPending = true;
    }

    Core::Result<void, EditorError> RecoveryService::Restore()
    {
        std::optional<std::string> text = Core::FileSystem::ReadText(GetPath());
        if (!text)
        {
            return EditorError(EditorText::RecoveryUnreadable, Core::Text(Core::EngineText::CannotReadFile));
        }
        JsonDocument document;
        if (Core::Result<void> parsed = Serialization::ParseJson(*text, document); !parsed)
        {
            return EditorError(EditorText::RecoveryUnreadable, parsed.GetError().GetText());
        }
        const JsonValue* collections = FindMember(document, CollectionsKey);
        if (!collections || !collections->IsArray())
        {
            return EditorError(EditorText::RecoveryUnreadable, GetPath().generic_string());
        }
        auto level = std::make_unique<Level::Level>(GetString(document, LevelNameKey));
        if (const JsonValue* settings = FindMember(document, SettingsKey); settings && settings->IsObject())
        {
            level->GetSettings().CopyFrom(*settings, level->GetSettings().GetAllocator());
        }
        for (const JsonValue& entry : collections->GetArray())
        {
            ReadRecoveredCollection(*level, entry);
        }
        Core::Guid recovered = Core::Guid::Parse(GetString(document, LevelAssetKey));
        ReadFileStamp(*level, recovered, document);
        level->SetAsset(FindOrCreateLevelAsset(*level, recovered));
        if (level->GetAsset() != recovered)
        {
            level->GetFileStamps().Remember(level->GetAsset());
        }
        m_isPending = false;
        m_context.GetLevelService().AdoptLevel(std::move(level));
        if (const JsonValue* edited = FindMember(document, EditedObjectKey))
        {
            const JsonValue* content = FindMember(*edited, DocumentKey);
            if (!content || !m_context.GetLevelObjectEditService().RestoreLevelObjectEditor(Core::Guid::Parse(GetString(*edited, AssetKey)), *content))
            {
                return EditorError(EditorText::RecoveryObjectFailed);
            }
        }
        return {};
    }
}
