#include "Assets/AssetDatabase.h"

#include "Assets/AssetFileSchema.h"
#include "Core/FileSystem.h"

namespace DeimosForge::Assets
{
    void AssetDatabase::LoadPathHistory()
    {
        m_pathHistory.clear();
        Serialization::JsonDocument document;
        if (!Serialization::LoadJsonFile(GetCacheDirectory() / PathHistoryFileName, document) || !document.IsObject())
        {
            return;
        }
        for (auto entry = document.MemberBegin(); entry != document.MemberEnd(); ++entry)
        {
            Core::Guid guid = Core::Guid::Parse(entry->name.GetString());
            if (guid.IsValid() && entry->value.IsString())
            {
                m_pathHistory[guid] = entry->value.GetString();
            }
        }
    }

    void AssetDatabase::UpdatePathHistory()
    {
        std::unordered_map<Core::Guid, std::string> history;
        for (const auto& [guid, record] : m_records)
        {
            history[guid] = record.path;
        }
        for (const auto& [guid, path] : m_pathHistory)
        {
            std::error_code error;
            if (!history.count(guid) && std::filesystem::exists(GetAssetsDirectory() / path, error))
            {
                history[guid] = path;
            }
        }
        if (history == m_pathHistory)
        {
            return;
        }
        m_pathHistory = std::move(history);
        Serialization::JsonDocument document;
        document.SetObject();
        auto& allocator = document.GetAllocator();
        for (const auto& [guid, path] : m_pathHistory)
        {
            document.AddMember(Serialization::MakeString(guid.ToString(), allocator), Serialization::MakeString(path, allocator), allocator);
        }
        Serialization::SaveJsonFile(GetCacheDirectory() / PathHistoryFileName, document);
    }

    const std::string* AssetDatabase::FindRecordedPath(const Core::Guid& guid) const
    {
        if (auto record = m_records.find(guid); record != m_records.end())
        {
            return &record->second.path;
        }
        auto recorded = m_pathHistory.find(guid);
        return recorded == m_pathHistory.end() ? nullptr : &recorded->second;
    }

    bool AssetDatabase::IsCopyOfRecorded(const std::filesystem::path& absolutePath, const Core::Guid& guid) const
    {
        const std::string* recorded = FindRecordedPath(guid);
        if (!recorded)
        {
            return false;
        }
        std::filesystem::path original = GetAssetsDirectory() / *recorded;
        std::error_code error;
        if (original == absolutePath || !std::filesystem::exists(original, error) || Core::FileSystem::IsSameFile(original, absolutePath))
        {
            return false;
        }
        Serialization::JsonDocument meta;
        return Serialization::LoadJsonFile(MetaPathFor(original), meta) && meta.IsObject() && Core::Guid::Parse(Serialization::GetString(meta, AssetFileSchema::Guid)) == guid;
    }
}
