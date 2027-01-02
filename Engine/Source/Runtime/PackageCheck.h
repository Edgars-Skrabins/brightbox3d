#pragma once

#include "Core/Result.h"
#include "Runtime/PackageManifest.h"
#include "Runtime/ProjectPackages.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace DeimosForge::Runtime::PackageCheck
{
    struct LoadedPackage
    {
        ProjectPackage package;
        PackageManifest manifest;

        std::vector<PackageDependency> GetDependencies() const;
    };

    std::vector<Core::Error> Check(const std::vector<LoadedPackage>& packages);
    std::vector<Core::Error> CheckProject(const std::filesystem::path& projectRoot, const ProjectPackages& packages, const std::map<std::string, std::filesystem::path>& replacedFolders = {});
    std::vector<Core::Error> FindChangedVersions(const std::filesystem::path& projectRoot, const ProjectPackages& packages);
}
