#include "Runtime/EnginePackages.h"

#include "Core/EngineInfo.h"
#include "Core/EngineLayout.h"
#include "Core/FileSystem.h"

#include <algorithm>
#include <optional>
#include <system_error>

namespace DeimosForge::Runtime::EnginePackages
{
    namespace
    {
        constexpr const char* LibraryPrefix = "Deimos";
        constexpr const char* FeaturesFolder = "Features";

        std::vector<std::filesystem::path> FindFolders(const std::filesystem::path& directory)
        {
            std::vector<std::filesystem::path> folders;
            std::error_code error;
            for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(directory, error))
            {
                if (entry.is_directory())
                {
                    folders.push_back(entry.path());
                }
            }
            std::ranges::sort(folders);
            return folders;
        }

        Module MakeModule(const std::string& package, const std::filesystem::path& folder)
        {
            return { package, LibraryPrefix + folder.filename().string(), folder / Core::EngineLayout::SourceTreeSourceFolder };
        }

        std::vector<Module> CollectModules()
        {
            std::vector<Module> modules;
            std::optional<std::filesystem::path> engineSource = Core::FileSystem::EngineSourceDirectory();
            if (!engineSource)
            {
                return modules;
            }
            for (const std::filesystem::path& folder : FindFolders(engineSource->parent_path().parent_path() / Core::EngineLayout::PackagesFolder))
            {
                std::string package = folder.filename().string();
                modules.push_back(MakeModule(package, folder));
                for (const std::filesystem::path& feature : FindFolders(folder / FeaturesFolder))
                {
                    modules.push_back(MakeModule(package, feature));
                }
            }
            return modules;
        }
    }

    const std::vector<Module>& GetModules()
    {
        static const std::vector<Module> modules = CollectModules();
        return modules;
    }

    bool IsEngineModule(const std::string& library)
    {
        return library == Core::EngineModuleName || std::ranges::any_of(GetModules(), [&](const Module& module) { return module.library == library; });
    }

    std::filesystem::path GetSourceDirectory(const std::string& library)
    {
        auto module = std::ranges::find(GetModules(), library, &Module::library);
        return module != GetModules().end() ? module->source : Core::FileSystem::EngineSourceDirectory().value_or(std::filesystem::path());
    }
}
