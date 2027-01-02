#include "Assets/AssetDatabase.h"

#include "Assets/AssetFileSchema.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/StringUtils.h"
#include "Serialization/Json.h"

#include <vector>

namespace DeimosForge::Assets
{
    namespace
    {
        bool CheckReadable(const std::string& path, const Serialization::JsonValue& content)
        {
            Core::Result<void> checked = Serialization::CheckJsonDepth(content);
            if (!checked)
            {
                Core::Log::Error(Core::Text(Core::EngineText::AssetNotWritten, path, checked.GetError().GetText()));
            }
            return checked.HasValue();
        }

        bool IsInsideAssets(const std::filesystem::path& relative)
        {
            return !relative.empty() && !relative.has_root_path() && *relative.begin() != "." && *relative.begin() != "..";
        }

        void AssignNewGuid(const std::filesystem::path& metaPath)
        {
            Serialization::JsonDocument meta;
            if (!Serialization::LoadJsonFile(metaPath, meta) || !meta.IsObject())
            {
                std::error_code error;
                std::filesystem::remove(metaPath, error);
                return;
            }
            Serialization::SetMember(meta, AssetFileSchema::Guid, Serialization::MakeString(Core::Guid::Generate().ToString(), meta.GetAllocator()), meta.GetAllocator());
            Serialization::SaveJsonFile(metaPath, meta);
        }

        void AssignNewGuidsInside(const std::filesystem::path& folder)
        {
            std::vector<std::filesystem::path> metas;
            std::error_code error;
            for (std::filesystem::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
            {
                if (Core::EndsWith(it->path().filename().string(), AssetDatabase::MetaExtension))
                {
                    metas.push_back(it->path());
                }
            }
            for (const std::filesystem::path& meta : metas)
            {
                AssignNewGuid(meta);
            }
        }
    }

    Core::Guid AssetDatabase::ImportOrRegister(const std::filesystem::path& absolutePath)
    {
        Refresh();
        const AssetRecord* record = FindRecordByPath(MakeRelativePath(absolutePath));
        return record ? record->guid : Core::Guid{};
    }

    std::string AssetDatabase::MakeUniquePath(const std::string& relativePath) const
    {
        std::filesystem::path path(relativePath);
        std::string filename = path.filename().string();
        size_t dot = filename.find('.');
        std::string stem = dot == std::string::npos ? filename : filename.substr(0, dot);
        std::string extension = dot == std::string::npos ? "" : filename.substr(dot);
        std::filesystem::path candidate = path;
        for (int index = 1; std::filesystem::exists(GetAssetsDirectory() / candidate); ++index)
        {
            candidate = path.parent_path() / (stem + " " + std::to_string(index) + extension);
        }
        return candidate.generic_string();
    }

    std::string AssetDatabase::MakeUniquePath(const std::string& folder, const std::string& name, AssetType type) const
    {
        std::string fileName = Core::FileSystem::ToValidFileName(name.empty() ? NewAssetName(type) : name) + AssetTypeExtension(type);
        return MakeUniquePath(folder.empty() ? fileName : folder + "/" + fileName);
    }

    Core::Guid AssetDatabase::CreateJsonAsset(const std::string& relativePath, const Serialization::JsonValue& content)
    {
        if (!CheckReadable(relativePath, content))
        {
            return {};
        }
        std::filesystem::path absolute = GetAssetsDirectory() / relativePath;
        if (!Serialization::SaveJsonFile(absolute, content))
        {
            Core::Log::Error(Core::Text(Core::EngineText::AssetWriteFailed, relativePath));
            return {};
        }
        return ImportOrRegister(absolute);
    }

    bool AssetDatabase::SaveJsonAsset(const Core::Guid& guid, const Serialization::JsonValue& content)
    {
        const AssetRecord* record = FindRecord(guid);
        if (!record || !CheckReadable(record->path, content))
        {
            return false;
        }
        return WriteSourceFile(guid, Serialization::WriteJson(content, Serialization::JsonFormat::Pretty));
    }

    bool AssetDatabase::WriteSourceFile(const Core::Guid& guid, const std::string& content)
    {
        AssetRecord record;
        {
            const AssetRecord* found = FindRecord(guid);
            if (!found)
            {
                return false;
            }
            record = *found;
        }
        if (!Core::FileSystem::WriteText(GetAbsolutePath(record), content))
        {
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            AssetRecord& stored = m_records[guid];
            stored.sourceStamp = ReadStamp(GetAbsolutePath(record));
            stored.sourceHash = 0;
            ++stored.contentVersion;
            m_loaded.erase(guid);
            ++m_revision;
        }
        OnAssetChanged.Broadcast(guid);
        return true;
    }

    bool AssetDatabase::MoveAsset(const Core::Guid& guid, const std::string& newRelativePath)
    {
        const AssetRecord* record = FindRecord(guid);
        if (!record)
        {
            return false;
        }
        std::filesystem::path relative = std::filesystem::path(newRelativePath).lexically_normal();
        if (!IsInsideAssets(relative) || IsIgnoredPath(relative))
        {
            return false;
        }
        std::filesystem::path from = GetAbsolutePath(*record);
        std::filesystem::path to = GetAssetsDirectory() / relative;
        if (from == to)
        {
            return true;
        }
        std::error_code error;
        if (std::filesystem::exists(to, error) && !Core::FileSystem::IsSameFile(from, to))
        {
            return false;
        }
        std::filesystem::create_directories(to.parent_path(), error);
        std::filesystem::rename(from, to, error);
        if (error)
        {
            return false;
        }
        std::filesystem::rename(MetaPathFor(from), MetaPathFor(to), error);
        if (error)
        {
            std::filesystem::rename(to, from, error);
            return false;
        }
        Refresh();
        return true;
    }

    Core::Guid AssetDatabase::DuplicateAsset(const Core::Guid& guid)
    {
        const AssetRecord* record = FindRecord(guid);
        if (!record || IsBuiltin(guid))
        {
            return {};
        }
        std::filesystem::path from = GetAbsolutePath(*record);
        std::string targetPath = MakeUniquePath(record->path);
        std::filesystem::path to = GetAssetsDirectory() / targetPath;
        std::error_code error;
        std::filesystem::copy(from, to, std::filesystem::copy_options::recursive, error);
        if (error)
        {
            Core::Log::Error(Core::Text(Core::EngineText::AssetWriteFailed, targetPath));
            return {};
        }
        std::filesystem::copy_file(MetaPathFor(from), MetaPathFor(to), error);
        if (!error)
        {
            AssignNewGuid(MetaPathFor(to));
        }
        if (record->type == AssetType::Folder)
        {
            AssignNewGuidsInside(to);
        }
        Refresh();
        const AssetRecord* duplicate = FindRecordByPath(targetPath);
        return duplicate ? duplicate->guid : Core::Guid{};
    }
}
