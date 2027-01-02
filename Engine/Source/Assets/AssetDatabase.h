#pragma once

#include "Assets/Asset.h"
#include "Assets/AssetImporter.h"
#include "Assets/AssetType.h"
#include "Core/Event.h"
#include "Core/FileSystem.h"
#include "Core/Guid.h"
#include "Core/Result.h"
#include "Serialization/Json.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace DeimosForge::Assets
{
    struct FileStamp
    {
        int64_t time = 0;
        uint64_t size = 0;

        bool operator==(const FileStamp&) const = default;
    };

    struct AssetRecord
    {
        Core::Guid guid;
        std::string path;
        std::string name;
        AssetType type = AssetType::Unknown;
        FileStamp sourceStamp;
        FileStamp metaStamp;
        uint64_t sourceHash = 0;
        uint64_t contentVersion = 0;
    };

    enum class AssetDatabaseMode
    {
        Editor,
        Cooked
    };

    class AssetDatabase
    {
    public:
        static constexpr const char* AssetsFolder = "Assets";
        static constexpr const char* CacheFolder = "Cache";
        static constexpr const char* CookedFolder = "Cooked";
        static constexpr const char* CookedManifestFileName = "Manifest.json";
        static constexpr const char* PathHistoryFileName = "AssetPaths.json";
        static constexpr const char* MetaExtension = ".meta";
        static constexpr const char* TempExtension = Core::FileSystem::TempExtension;
        static constexpr const char* CookedExtension = ".bin";
        static constexpr const char* BuiltinFolder = "Builtin";

        static AssetDatabase& Get();
        static bool IsIgnoredPath(const std::filesystem::path& path);
        static FileStamp ReadStamp(const std::filesystem::path& path);

        bool Open(const std::filesystem::path& projectRoot, AssetDatabaseMode mode = AssetDatabaseMode::Editor);
        void Close();
        bool IsOpen() const { return m_isOpen; }
        AssetDatabaseMode GetMode() const { return m_mode; }

        const std::filesystem::path& GetProjectRoot() const { return m_projectRoot; }
        std::filesystem::path GetAssetsDirectory() const { return m_projectRoot / AssetsFolder; }
        std::filesystem::path GetCacheDirectory() const { return m_projectRoot / CacheFolder; }
        std::filesystem::path GetCookedDirectory() const;
        std::filesystem::path GetAbsolutePath(const AssetRecord& record) const;
        std::filesystem::path MetaPathFor(const std::filesystem::path& absolutePath) const;

        void Refresh();
        void ProcessFileChanges(const std::vector<std::filesystem::path>& changedPaths);

        const AssetRecord* FindRecord(const Core::Guid& guid) const;
        const AssetRecord* FindRecordByPath(const std::string& relativePath) const;
        Core::Guid ResolveReference(const std::string& reference) const;
        std::vector<AssetRecord> GetRecords(AssetType type = AssetType::Unknown) const;
        std::string MakeRelativePath(const std::filesystem::path& absolutePath) const;

        Core::Result<std::shared_ptr<Asset>> LoadAsset(const Core::Guid& guid);

        template <typename T>
        Core::Result<std::shared_ptr<T>> Load(const Core::Guid& guid)
        {
            Core::Result<std::shared_ptr<Asset>> asset = LoadAsset(guid);
            if (!asset)
            {
                return asset.GetError();
            }
            if (!asset->IsA(T::StaticType()))
            {
                return Core::Error(Core::EngineText::AssetWrongType, asset->GetPath(), T::StaticType().GetName());
            }
            return std::static_pointer_cast<T>(*asset);
        }

        std::shared_ptr<Asset> FindLoaded(const Core::Guid& guid) const;
        void Unload(const Core::Guid& guid);
        void UnloadAll();
        Core::Result<std::vector<uint8_t>> CookAsset(const AssetRecord& record);
        std::vector<Core::Error> CookAll();
        std::vector<std::filesystem::path> GetCookedFiles() const;

        Core::Guid ImportOrRegister(const std::filesystem::path& absolutePath);
        Core::Guid CreateJsonAsset(const std::string& relativePath, const Serialization::JsonValue& content);
        bool SaveJsonAsset(const Core::Guid& guid, const Serialization::JsonValue& content);
        bool WriteSourceFile(const Core::Guid& guid, const std::string& content);
        bool MoveAsset(const Core::Guid& guid, const std::string& newRelativePath);
        Core::Guid DuplicateAsset(const Core::Guid& guid);
        std::string MakeUniquePath(const std::string& relativePath) const;
        std::string MakeUniquePath(const std::string& folder, const std::string& name, AssetType type) const;

        std::unique_ptr<Reflection::EngineObject> LoadImportSettings(const AssetRecord& record) const;
        bool SaveImportSettings(const Core::Guid& guid, const Reflection::EngineObject& settings);

        using BuiltinFactory = std::function<std::shared_ptr<Asset>()>;
        void RegisterBuiltin(const Core::Guid& guid, const std::string& path, AssetType type, BuiltinFactory factory);
        bool IsBuiltin(const Core::Guid& guid) const;

        void RegisterImporter(AssetType type, std::shared_ptr<AssetImporter> importer, const std::string& module);
        AssetImporter* GetImporter(AssetType type) const;
        std::string GetMissingPackage(AssetType type) const;

        Core::Event<const Core::Guid&> OnAssetChanged;
        Core::Event<const Core::Guid&> OnAssetRemoved;
        Core::Event<> OnRefreshed;
        uint64_t GetRevision() const { return m_revision; }

    private:
        struct ImporterEntry
        {
            std::shared_ptr<AssetImporter> importer;
            std::string module;
        };

        struct LoadFailure
        {
            uint64_t contentVersion = 0;
            Core::Error error;
        };

        struct AssetScan
        {
            std::vector<Core::Guid> changed;
            std::unordered_set<Core::Guid> seen;
            std::error_code error;
        };

        struct AssetRefresh
        {
            std::vector<Core::Guid> changed;
            std::vector<Core::Guid> removed;
        };

        AssetDatabase();

        void ReportDamagedMeta(const std::filesystem::path& metaPath);
        bool ReadOrCreateMeta(const std::filesystem::path& absolutePath, AssetType type, Core::Guid& guid);
        std::filesystem::path CookedPathFor(const Core::Guid& guid) const;
        uint64_t ComputeSourceHash(const AssetRecord& record) const;
        std::unique_ptr<Reflection::EngineObject> CreateImportSettings(AssetType type) const;
        void RegisterRecord(AssetRecord record);
        void ForgetPath(const AssetRecord& record);
        AssetImporter* ImporterFor(AssetType type) const;
        const AssetRecord* FindRecordUnlocked(const Core::Guid& guid) const;
        AssetRecord DescribeAsset(const std::filesystem::path& path, AssetType type, const Core::Guid& guid) const;
        bool RegisterScanned(AssetRecord record);
        AssetScan ScanAssets();
        std::optional<AssetRefresh> RefreshRecords();
        void LoadPathHistory();
        void UpdatePathHistory();
        const std::string* FindRecordedPath(const Core::Guid& guid) const;
        bool IsCopyOfRecorded(const std::filesystem::path& absolutePath, const Core::Guid& guid) const;
        std::vector<Core::Guid> RemoveMissing(const std::unordered_set<Core::Guid>& seen);
        std::shared_ptr<Asset> LoadBuiltin(const Core::Guid& guid);
        Core::Result<std::shared_ptr<Asset>> LoadRecord(const AssetRecord& record);
        void StoreSourceHash(const AssetRecord& record, uint64_t hash);
        bool ReadCookedPayload(const AssetRecord& record, const AssetImporter& importer, std::vector<uint8_t>& payload);
        void LoadCookedManifest();
        void SaveCookedManifest() const;
        void RegisterDefaultImporters();

        mutable std::mutex m_mutex;
        std::recursive_mutex m_cookMutex;
        bool m_isOpen = false;
        AssetDatabaseMode m_mode = AssetDatabaseMode::Editor;
        std::filesystem::path m_projectRoot;
        std::unordered_map<Core::Guid, AssetRecord> m_records;
        std::unordered_map<std::string, Core::Guid> m_pathIndex;
        std::unordered_map<Core::Guid, std::string> m_pathHistory;
        std::set<std::filesystem::path> m_damagedMetas;
        std::unordered_map<Core::Guid, std::shared_ptr<Asset>> m_loaded;
        std::unordered_map<Core::Guid, LoadFailure> m_failures;
        std::unordered_map<int, ImporterEntry> m_importers;
        std::unordered_map<Core::Guid, std::pair<AssetRecord, BuiltinFactory>> m_builtins;
        uint64_t m_revision = 0;
    };

    bool IsAbsentAsset(const Core::Error& error);
    void ReportLoadFailure(const Core::Error& error);

    template <typename T>
    struct AssetReference
    {
        static constexpr Reflection::PropertyKind ReflectionKind = Reflection::PropertyKind::AssetReference;
        static constexpr AssetType ReflectionAssetType = T::Type;

        Core::Guid guid;

        AssetReference() = default;
        explicit AssetReference(const Core::Guid& value) : guid(value) {}

        Core::Result<std::shared_ptr<T>> Load() const
        {
            return AssetDatabase::Get().Load<T>(guid);
        }

        bool IsSet() const { return guid.IsValid(); }
        void Clear() { guid = Core::Guid{}; }
        bool operator==(const AssetReference& other) const { return guid == other.guid; }
        bool operator!=(const AssetReference& other) const { return guid != other.guid; }
    };
}
