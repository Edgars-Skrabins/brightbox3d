#include "Runtime/EnginePackages.h"

#include "Core/EngineInfo.h"
#include "Core/EngineLayout.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/SharedLibrary.h"
#include "Runtime/PackageSchema.h"
#include "Runtime/ProjectPackages.h"

#include <algorithm>
#include <optional>
#include <system_error>

namespace DeimosForge::Runtime::EnginePackages
{
    namespace
    {
        constexpr const char* LibraryPrefix = "Deimos";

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

        Module MakeModule(const std::string& package, const std::string& feature, const std::filesystem::path& folder)
        {
            return { package, feature, LibraryPrefix + folder.filename().string(), folder / PackageSchema::SourceFolder };
        }

        std::vector<Module> CollectModules()
        {
            std::vector<Module> modules;
            for (const std::filesystem::path& folder : FindFolders(GetDirectory()))
            {
                std::string package = folder.filename().string();
                if (!std::filesystem::exists(folder / PackageSchema::ManifestFileName))
                {
                    continue;
                }
                modules.push_back(MakeModule(package, {}, folder));
                for (const std::filesystem::path& feature : FindFolders(folder / PackageSchema::FeaturesFolder))
                {
                    modules.push_back(MakeModule(package, feature.filename().string(), feature));
                }
            }
            return modules;
        }

        bool IsAdded(const Module& module, const ProjectPackages& packages)
        {
            const ProjectPackage* package = packages.Find(module.package);
            return package && package->source == PackageSource::Engine && (module.feature.empty() || package->HasFeature(module.feature));
        }
    }

    std::filesystem::path GetDirectory()
    {
        std::optional<std::filesystem::path> engineSource = Core::FileSystem::EngineSourceDirectory();
        return engineSource ? engineSource->parent_path().parent_path() / Core::EngineLayout::PackagesFolder : std::filesystem::path();
    }

    const std::vector<Module>& GetModules()
    {
        static const std::vector<Module> modules = CollectModules();
        return modules;
    }

    std::vector<Module> GetAddedModules(const ProjectPackages& packages)
    {
        std::vector<Module> modules = GetModules();
        std::erase_if(modules, [&](const Module& module) { return !IsAdded(module, packages); });
        return modules;
    }

    std::map<std::string, std::string> GetMissingModules(const ProjectPackages& packages)
    {
        std::map<std::string, std::string> missing;
        for (const Module& module : GetModules())
        {
            if (!IsAdded(module, packages))
            {
                missing[module.library] = module.feature.empty() ? module.package : module.package + PackageSchema::FeatureSeparator + module.feature;
            }
        }
        return missing;
    }

    bool IsEnginePackage(const std::string& name)
    {
        return std::ranges::any_of(GetModules(), [&](const Module& module) { return module.package == name; });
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

    Core::Result<void> LoadLibraries(const std::vector<std::string>& names)
    {
        for (const std::string& name : names)
        {
            Core::SharedLibrary library;
            if (Core::Result<void> loaded = library.Load(Core::FileSystem::ExecutableDirectory() / Core::SharedLibrary::PlatformFileName(name)); !loaded)
            {
                return Core::Error(Core::EngineText::PlayerPackageLoadFailed, name, loaded.GetError().GetText());
            }
            library.KeepLoaded();
        }
        return {};
    }

    ProjectPackages AllPackages()
    {
        ProjectPackages packages;
        for (const Module& module : GetModules())
        {
            const ProjectPackage* existing = packages.Find(module.package);
            ProjectPackage package = existing ? *existing : ProjectPackage{ .name = module.package };
            if (!module.feature.empty())
            {
                package.features.push_back(module.feature);
            }
            packages.Set(std::move(package));
        }
        return packages;
    }
}
