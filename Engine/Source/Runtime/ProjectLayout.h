#pragma once

#include "Assets/AssetDatabase.h"

#include <string>

namespace DeimosForge::Runtime::ProjectLayout
{
    inline constexpr const char* ProjectFileName = "Project.deimosproject";
    inline constexpr const char* UpgradeMarkerFileName = "UnfinishedUpgrade.json";
    inline constexpr const char* AssetsFolder = Assets::AssetDatabase::AssetsFolder;
    inline constexpr const char* CacheFolder = Assets::AssetDatabase::CacheFolder;
    inline constexpr const char* ScriptsFolder = "Scripts";
    inline constexpr const char* LevelsFolder = "Levels";
    inline constexpr const char* BinariesFolder = "Binaries";
    inline constexpr const char* StagingFolder = "Staging";
    inline constexpr const char* BuildFolder = "Build";
    inline constexpr const char* CompileCacheFolder = "Build";
    inline constexpr const char* HotReloadCacheFolder = "HotReload";
    inline constexpr const char* RecoveryFolder = "Recovery";
    inline constexpr const char* SavesFolder = "Saves";
    inline constexpr const char* AutomatedSavesFolder = "AutomatedSaves";
    inline constexpr const char* GitIgnoreFileName = ".gitignore";
    inline constexpr const char* CMakeListsFileName = "CMakeLists.txt";

    inline std::string LevelAssetPath(const std::string& levelName)
    {
        return std::string(LevelsFolder) + "/" + levelName + Assets::AssetTypeExtension(Assets::AssetType::Level);
    }
}
