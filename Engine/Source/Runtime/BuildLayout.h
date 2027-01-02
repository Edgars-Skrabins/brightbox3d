#pragma once

#include "Core/EngineInfo.h"

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Runtime::BuildLayout
{
    inline constexpr const char* PlayerExecutableName = "DeimosPlayer";
    inline constexpr const char* LicensesFileName = "ThirdPartyLicenses.txt";
    inline constexpr const char* CrashLogFileName = "CrashLog.txt";
    inline constexpr const char* BuiltFilesFileName = "BuiltFiles.txt";
    inline constexpr const char* EngineLibraryName = Core::EngineModuleName;

    const char* PlatformFolderName();
    std::string PlayerExecutableFileName(const std::string& baseName = PlayerExecutableName);
    std::string EngineLibraryFileName();
    std::vector<std::filesystem::path> FindSystemLibraries(const std::filesystem::path& directory);
    std::filesystem::path GetCookedDirectory(const std::filesystem::path& buildRoot);
    std::filesystem::path GetEngineContentDirectory(const std::filesystem::path& buildRoot);
    std::filesystem::path GetPackageContentDirectory(const std::filesystem::path& buildRoot, const std::string& package);
    std::filesystem::path GetGameModulePath(const std::filesystem::path& buildRoot, const std::string& gameModule);
    std::filesystem::path GetManifestPath(const std::filesystem::path& buildRoot);
}
