#include "Runtime/BuildLayout.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineLayout.h"
#include "Core/FileSystem.h"
#include "Core/SharedLibrary.h"
#include "Core/StringUtils.h"
#include "Runtime/GameManifest.h"

#include <algorithm>
#include <system_error>

namespace DeimosForge::Runtime::BuildLayout
{
    namespace
    {
#if defined(_WIN32)
        constexpr const char* ExecutableExtension = ".exe";
        constexpr const char* PlatformFolder = "Windows";
#elif defined(__APPLE__)
        constexpr const char* ExecutableExtension = "";
        constexpr const char* PlatformFolder = "macOS";
#else
        constexpr const char* ExecutableExtension = "";
        constexpr const char* PlatformFolder = "Linux";
#endif
        constexpr const char* SystemLibraryPrefixes[] = { "concrt140", "msvcp140", "vcruntime140" };
    }

    const char* PlatformFolderName()
    {
        return PlatformFolder;
    }

    std::string PlayerExecutableFileName(const std::string& baseName)
    {
        return baseName + ExecutableExtension;
    }

    std::string EngineLibraryFileName()
    {
        return Core::SharedLibrary::PlatformFileName(EngineLibraryName);
    }

    std::vector<std::filesystem::path> FindSystemLibraries(const std::filesystem::path& directory)
    {
        std::vector<std::filesystem::path> libraries;
        std::error_code error;
        for (std::filesystem::directory_iterator it(directory, error); !error && it != std::filesystem::directory_iterator(); it.increment(error))
        {
            std::string name = Core::ToLower(it->path().filename().string());
            if (std::ranges::any_of(SystemLibraryPrefixes, [&](const char* prefix) { return Core::StartsWith(name, prefix); }))
            {
                libraries.push_back(it->path());
            }
        }
        return libraries;
    }

    std::filesystem::path GetCookedDirectory(const std::filesystem::path& buildRoot)
    {
        return buildRoot / Assets::AssetDatabase::CookedFolder;
    }

    std::filesystem::path GetEngineContentDirectory(const std::filesystem::path& buildRoot)
    {
        return buildRoot / Core::EngineLayout::ContentFolder;
    }

    std::filesystem::path GetPackageContentDirectory(const std::filesystem::path& buildRoot, const std::string& package)
    {
        return buildRoot / Core::EngineLayout::PackageContentFolder / package;
    }

    std::filesystem::path GetGameModulePath(const std::filesystem::path& buildRoot, const std::string& gameModule)
    {
        return buildRoot / Core::SharedLibrary::PlatformFileName(gameModule);
    }

    std::filesystem::path GetManifestPath(const std::filesystem::path& buildRoot)
    {
        return buildRoot / GameManifest::FileName;
    }
}
