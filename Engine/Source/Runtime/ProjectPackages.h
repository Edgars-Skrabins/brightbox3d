#pragma once

#include "Core/Result.h"
#include "Serialization/Json.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    enum class PackageSource : uint8_t
    {
        Engine,
        Folder,
        Git,
        Count
    };

    struct ProjectPackage
    {
        std::string name;
        PackageSource source = PackageSource::Engine;
        std::vector<std::string> features;
        std::string path;
        std::string url;
        std::string commit;
        std::string version;

        bool HasFeature(const std::string& feature) const;
        std::filesystem::path GetFolder(const std::filesystem::path& projectRoot) const;

        bool operator==(const ProjectPackage&) const = default;
    };

    class ProjectPackages
    {
    public:
        ProjectPackages() = default;
        explicit ProjectPackages(std::vector<ProjectPackage> packages) : m_packages(std::move(packages)) {}

        static Core::Result<ProjectPackages> Load(const std::filesystem::path& projectRoot);
        Core::Result<void> Save(const std::filesystem::path& projectRoot) const;

        const std::vector<ProjectPackage>& GetAll() const { return m_packages; }
        const ProjectPackage* Find(const std::string& name) const;
        void Set(ProjectPackage package);
        void Remove(const std::string& name);

    private:
        std::vector<ProjectPackage> m_packages;
    };

    const char* PackageSourceName(PackageSource source);
    Serialization::JsonValue WritePackage(const ProjectPackage& package, Serialization::JsonAllocator& allocator);
}
