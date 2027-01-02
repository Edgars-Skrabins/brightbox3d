#pragma once

#include "Core/Result.h"

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    struct PackageDependency
    {
        std::string name;
        std::string version;
        std::string url;
        std::string revision;
    };

    struct PackageFeature
    {
        std::string name;
        std::string description;
        std::vector<PackageDependency> dependencies;
    };

    struct PackageManifest
    {
        std::string name;
        std::string version;
        std::string engine;
        std::string description;
        std::vector<PackageDependency> dependencies;
        std::vector<PackageFeature> features;

        const PackageFeature* FindFeature(const std::string& feature) const;

        static Core::Result<PackageManifest> Load(const std::filesystem::path& folder);
    };
}
