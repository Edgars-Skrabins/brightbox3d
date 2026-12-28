#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Level/LevelAssets.h"
#include "Level/LevelFileSchema.h"
#include "Level/LevelSerializer.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace BrightBox3D::Level
{
    using Serialization::FindMember;
    using Serialization::GetString;
    using Serialization::JsonDocument;
    using Serialization::JsonValue;
    using Serialization::MakeString;

    namespace
    {
        class CollectionCopies
        {
        public:
            CollectionCopies(const std::string& sourcePath, const std::string& copyPath) : m_sourceFolder(sourcePath + "/"), m_copyFolder(copyPath + "/") {}

            Core::Guid Get(const Core::Guid& collection)
            {
                Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
                const Assets::AssetRecord* record = database.FindRecord(collection);
                if (!record)
                {
                    return collection;
                }
                auto existing = m_copies.find(collection);
                if (existing != m_copies.end())
                {
                    return existing->second;
                }
                const Assets::AssetRecord* copied = record->path.starts_with(m_sourceFolder) ? database.FindRecordByPath(m_copyFolder + record->path.substr(m_sourceFolder.size())) : nullptr;
                Core::Guid copy = copied ? copied->guid : database.DuplicateAsset(collection);
                m_copies[collection] = copy;
                return copy;
            }

        private:
            std::string m_sourceFolder;
            std::string m_copyFolder;
            std::unordered_map<Core::Guid, Core::Guid> m_copies;
        };

        std::vector<Assets::AssetRecord> FindCopiedLevels(const Assets::AssetRecord& copy)
        {
            if (copy.type == Assets::AssetType::Level)
            {
                return { copy };
            }
            std::vector<Assets::AssetRecord> levels = Assets::AssetDatabase::Get().GetRecords(Assets::AssetType::Level);
            std::erase_if(levels, [&](const Assets::AssetRecord& level) { return !level.path.starts_with(copy.path + "/"); });
            return levels;
        }

        void GiveOwnCollections(const Assets::AssetRecord& level, CollectionCopies& copies)
        {
            Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
            Core::Result<std::shared_ptr<LevelAsset>> asset = database.Load<LevelAsset>(level.guid);
            if (!asset)
            {
                Assets::ReportLoadFailure(asset.GetError());
                return;
            }
            JsonDocument document;
            document.CopyFrom(asset->GetDocument(), document.GetAllocator());
            const JsonValue* collections = FindMember(document, LevelFileSchema::Collections);
            if (!collections || !collections->IsArray())
            {
                return;
            }
            JsonValue owned(rapidjson::kArrayType);
            for (const JsonValue& entry : collections->GetArray())
            {
                Core::Guid copy = copies.Get(Core::Guid::Parse(GetString(entry, LevelFileSchema::Collection)));
                if (!copy.IsValid())
                {
                    continue;
                }
                JsonValue updated;
                updated.CopyFrom(entry, document.GetAllocator());
                Serialization::SetMember(updated, LevelFileSchema::Collection, MakeString(copy.ToString(), document.GetAllocator()), document.GetAllocator());
                owned.PushBack(updated, document.GetAllocator());
            }
            Serialization::SetMember(document, LevelFileSchema::Collections, std::move(owned), document.GetAllocator());
            if (!database.SaveJsonAsset(level.guid, document))
            {
                Core::Log::Error(Core::Text(Core::EngineText::AssetWriteFailed, level.path));
            }
        }
    }

    Core::Guid LevelSerializer::DuplicateAsset(const Core::Guid& asset)
    {
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        const Assets::AssetRecord* source = database.FindRecord(asset);
        std::string sourcePath = source ? source->path : std::string();
        Core::Guid copy = database.DuplicateAsset(asset);
        const Assets::AssetRecord* found = database.FindRecord(copy);
        if (!found)
        {
            return {};
        }
        Assets::AssetRecord record = *found;
        if (record.type != Assets::AssetType::Level && record.type != Assets::AssetType::Folder)
        {
            return copy;
        }
        CollectionCopies copies(sourcePath, record.path);
        for (const Assets::AssetRecord& level : FindCopiedLevels(record))
        {
            GiveOwnCollections(level, copies);
        }
        return copy;
    }
}
