#include "Runtime/PackageCheck.h"

#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/StringUtils.h"
#include "Core/Version.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/PackageSchema.h"

#include <algorithm>
#include <format>
#include <optional>

namespace DeimosForge::Runtime::PackageCheck
{
    namespace
    {
        constexpr const char* AnyPatch = ".0";

        struct Requirement
        {
            std::string by;
            PackageDependency dependency;
        };

        Core::Version VersionOf(const std::string& text)
        {
            return Core::Version::Parse(text).value_or(Core::Version());
        }

        PackageManifest RecordedManifest(const ProjectPackage& package)
        {
            Core::Version engine = Core::Version::Engine();
            PackageManifest manifest{ .name = package.name, .version = package.version, .engine = std::format("{}.{}", engine.major, engine.minor) };
            for (const std::string& feature : package.features)
            {
                manifest.features.push_back({ .name = feature });
            }
            return manifest;
        }

        void CheckNames(const std::vector<LoadedPackage>& packages, std::vector<Core::Error>& errors)
        {
            for (auto it = packages.begin(); it != packages.end(); ++it)
            {
                const ProjectPackage& package = it->package;
                if (std::any_of(packages.begin(), it, [&](const LoadedPackage& other) { return Core::ToLower(other.package.name) == Core::ToLower(package.name); }))
                {
                    errors.emplace_back(Core::EngineText::PackageListedTwice, package.name);
                }
                if (package.source != PackageSource::Engine && EnginePackages::IsEnginePackage(package.name))
                {
                    errors.emplace_back(Core::EngineText::PackageNameTaken, package.name);
                }
                if (it->manifest.name != package.name)
                {
                    errors.emplace_back(Core::EngineText::PackageNameDiffers, package.name, it->manifest.name);
                }
                for (const std::string& feature : package.features)
                {
                    if (!it->manifest.FindFeature(feature))
                    {
                        errors.emplace_back(Core::EngineText::PackageFeatureUnknown, package.name, feature);
                    }
                }
            }
        }

        void CheckEngineVersions(const std::vector<LoadedPackage>& packages, std::vector<Core::Error>& errors)
        {
            for (const LoadedPackage& loaded : packages)
            {
                if (loaded.package.source == PackageSource::Engine)
                {
                    continue;
                }
                std::optional<Core::Version> engine = Core::Version::Parse(loaded.manifest.engine + AnyPatch);
                if (!engine || !engine->IsCompatibleWith(Core::Version::Engine()))
                {
                    errors.emplace_back(Core::EngineText::PackageEngineVersion, loaded.package.name, loaded.manifest.engine, Core::EngineVersion);
                }
                if (loaded.manifest.version.empty())
                {
                    errors.emplace_back(Core::EngineText::PackageFieldInvalid, PackageSchema::Version, loaded.package.name);
                }
            }
        }

        void CheckRequirement(const std::vector<LoadedPackage>& packages, const Requirement& requirement, std::vector<Core::Error>& errors)
        {
            const PackageDependency& needed = requirement.dependency;
            auto found = std::ranges::find(packages, needed.name, [](const LoadedPackage& loaded) { return loaded.package.name; });
            if (found == packages.end())
            {
                errors.emplace_back(Core::EngineText::PackageNeeded, requirement.by, needed.name);
                return;
            }
            if (found->package.source == PackageSource::Engine || needed.version.empty())
            {
                return;
            }
            Core::Version version = VersionOf(found->manifest.version);
            Core::Version least = VersionOf(needed.version);
            if (version.major != least.major || version < least)
            {
                errors.emplace_back(Core::EngineText::PackageVersionNeeded, requirement.by, needed.name, needed.version, found->manifest.version);
            }
        }

        bool AreInConflict(const Requirement& a, const Requirement& b)
        {
            return a.dependency.name == b.dependency.name && !a.dependency.version.empty() && !b.dependency.version.empty() && VersionOf(a.dependency.version).major != VersionOf(b.dependency.version).major;
        }

        void CheckRequirements(const std::vector<LoadedPackage>& packages, std::vector<Core::Error>& errors)
        {
            std::vector<Requirement> requirements;
            for (const LoadedPackage& loaded : packages)
            {
                for (PackageDependency& dependency : loaded.GetDependencies())
                {
                    requirements.push_back({ loaded.package.name, std::move(dependency) });
                }
            }
            for (auto it = requirements.begin(); it != requirements.end(); ++it)
            {
                auto other = std::find_if(requirements.begin(), it, [&](const Requirement& earlier) { return AreInConflict(earlier, *it); });
                if (other != it)
                {
                    errors.emplace_back(Core::EngineText::PackageConflict, other->by, it->by, it->dependency.name, other->dependency.version, it->dependency.version);
                    continue;
                }
                CheckRequirement(packages, *it, errors);
            }
        }
    }

    std::vector<PackageDependency> LoadedPackage::GetDependencies() const
    {
        std::vector<PackageDependency> dependencies = manifest.dependencies;
        for (const std::string& name : package.features)
        {
            if (const PackageFeature* feature = manifest.FindFeature(name))
            {
                dependencies.insert(dependencies.end(), feature->dependencies.begin(), feature->dependencies.end());
            }
        }
        return dependencies;
    }

    std::vector<Core::Error> Check(const std::vector<LoadedPackage>& packages)
    {
        std::vector<Core::Error> errors;
        CheckNames(packages, errors);
        CheckEngineVersions(packages, errors);
        CheckRequirements(packages, errors);
        return errors;
    }

    std::vector<Core::Error> CheckProject(const std::filesystem::path& projectRoot, const ProjectPackages& packages, const std::map<std::string, std::filesystem::path>& replacedFolders)
    {
        std::vector<Core::Error> errors;
        std::vector<LoadedPackage> loaded;
        for (const ProjectPackage& package : packages.GetAll())
        {
            if (package.source == PackageSource::Engine && !EnginePackages::IsEnginePackage(package.name))
            {
                errors.emplace_back(Core::EngineText::PackageUnknown, package.name);
                loaded.push_back({ package, RecordedManifest(package) });
                continue;
            }
            auto replaced = replacedFolders.find(package.name);
            Core::Result<PackageManifest> manifest = PackageManifest::Load(replaced == replacedFolders.end() ? package.GetFolder(projectRoot) : replaced->second);
            if (!manifest)
            {
                errors.push_back(manifest.GetError());
            }
            loaded.push_back({ package, manifest ? *manifest : RecordedManifest(package) });
        }
        std::vector<Core::Error> problems = Check(loaded);
        errors.insert(errors.end(), problems.begin(), problems.end());
        return errors;
    }

    std::vector<Core::Error> FindChangedVersions(const std::filesystem::path& projectRoot, const ProjectPackages& packages)
    {
        std::vector<Core::Error> changes;
        for (const ProjectPackage& package : packages.GetAll())
        {
            Core::Result<PackageManifest> manifest = PackageManifest::Load(package.GetFolder(projectRoot));
            if (package.source == PackageSource::Folder && manifest && manifest->version != package.version)
            {
                changes.emplace_back(Core::EngineText::PackageVersionChanged, package.name, manifest->version, package.version);
            }
        }
        return changes;
    }
}
