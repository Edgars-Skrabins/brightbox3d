#include "UserSettings.h"

#include "Core/FileSystem.h"
#include "EditorLayout.h"
#include "Platform/Shell.h"

namespace BrightBox3D::Editor::UserSettings
{
    std::filesystem::path Directory()
    {
        std::filesystem::path home = Platform::Shell::UserDirectory();
        std::filesystem::path directory = home.empty() ? Core::FileSystem::ExecutableDirectory() / EditorLayout::PortableSettingsFolder : home / EditorLayout::UserSettingsFolder;
        Core::FileSystem::EnsureDirectory(directory);
        return directory;
    }
}
