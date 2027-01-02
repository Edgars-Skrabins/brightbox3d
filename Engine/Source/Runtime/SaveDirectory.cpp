#include "Runtime/SaveDirectory.h"

#include "Core/FileSystem.h"
#include "Platform/Shell.h"
#include "Runtime/ProjectLayout.h"

namespace DeimosForge::Runtime::SaveDirectory
{
    namespace
    {
        constexpr const char* WindowsExecutableExtension = ".exe";
    }

    std::filesystem::path ForProject(const std::filesystem::path& root)
    {
        return root / ProjectLayout::CacheFolder / ProjectLayout::SavesFolder;
    }

    std::filesystem::path ForPackagedGame()
    {
        std::filesystem::path executable = Core::FileSystem::ExecutablePath().filename();
        if (executable.extension() == WindowsExecutableExtension)
        {
            executable.replace_extension();
        }
        return Platform::Shell::ApplicationDataDirectory() / executable;
    }

    std::filesystem::path ResetForAutomatedRun(const std::filesystem::path& root)
    {
        std::filesystem::path directory = root / ProjectLayout::CacheFolder / ProjectLayout::AutomatedSavesFolder;
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
        return directory;
    }
}
