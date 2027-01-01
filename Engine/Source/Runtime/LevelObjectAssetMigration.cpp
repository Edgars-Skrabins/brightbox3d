#include "Runtime/LevelObjectAssetMigration.h"

#include "Assets/AssetDatabase.h"
#include "Assets/AssetFileSchema.h"
#include "Assets/AssetType.h"
#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Level/LevelFileSchema.h"
#include "Runtime/Project.h"
#include "Serialization/Json.h"

#include <vector>

namespace DeimosForge::Runtime
{
    namespace
    {
        bool SetString(const std::filesystem::path& path, const char* key, const char* value)
        {
            Serialization::JsonDocument document;
            if (!Serialization::LoadJsonFile(path, document) || !document.IsObject())
            {
                return true;
            }
            Serialization::SetMember(document, key, Serialization::JsonValue(value, document.GetAllocator()), document.GetAllocator());
            return Serialization::SaveJsonFile(path, document);
        }
    }

    Core::Result<int> MigrateLegacyLevelObjectAssets(const Project& project)
    {
        std::error_code error;
        std::vector<std::filesystem::path> legacy;
        for (auto it = std::filesystem::recursive_directory_iterator(project.GetAssetsDirectory(), error); !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error))
        {
            if (it->is_regular_file() && it->path().extension() == Assets::AssetFileSchema::LegacyLevelObjectExtension)
            {
                legacy.push_back(it->path());
            }
        }
        if (error)
        {
            return Core::Error(Core::EngineText::ProjectCopyFailed, project.GetAssetsDirectory().generic_string(), error.message());
        }
        const char* variantName = Assets::AssetTypeName(Assets::AssetType::LevelObjectVariant);
        for (const std::filesystem::path& path : legacy)
        {
            std::filesystem::path renamed = path;
            renamed.replace_extension(Assets::AssetTypeExtension(Assets::AssetType::LevelObjectVariant));
            std::filesystem::rename(path, renamed, error);
            if (error)
            {
                return Core::Error(Core::EngineText::VariantMigrationFailed, path.generic_string(), variantName, error.message());
            }
            std::filesystem::path meta = path.string() + Assets::AssetDatabase::MetaExtension;
            std::filesystem::path renamedMeta = renamed.string() + Assets::AssetDatabase::MetaExtension;
            if (std::filesystem::exists(meta))
            {
                std::filesystem::rename(meta, renamedMeta, error);
                if (error)
                {
                    return Core::Error(Core::EngineText::VariantMigrationFailed, meta.generic_string(), variantName, error.message());
                }
                if (!SetString(renamedMeta, Assets::AssetFileSchema::Type, variantName))
                {
                    return Core::Error(Core::EngineText::VariantMigrationFailed, meta.generic_string(), variantName, Core::Text(Core::EngineText::CannotWriteFile));
                }
            }
            if (!SetString(renamed, Level::LevelFileSchema::AssetKind, variantName))
            {
                return Core::Error(Core::EngineText::VariantMigrationFailed, path.generic_string(), variantName, Core::Text(Core::EngineText::CannotWriteFile));
            }
            Core::Log::Info(Core::Text(Core::EngineText::VariantMigrated, path.filename().string(), Assets::AssetTypeName(Assets::AssetType::LevelObjectVariant), renamed.filename().string()));
        }
        return static_cast<int>(legacy.size());
    }
}
