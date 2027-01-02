#include "Runtime/PackageManifest.h"

#include "Core/EngineText.h"
#include "Runtime/PackageSchema.h"

#include <algorithm>

namespace DeimosForge::Runtime
{
    using Serialization::GetString;
    using Serialization::JsonValue;

    namespace
    {
        Core::Result<PackageDependency> ReadDependency(const JsonValue& entry)
        {
            Core::Result<std::string> name = PackageSchema::ReadName(GetString(entry, PackageSchema::Name));
            if (!name)
            {
                return name.GetError();
            }
            Core::Result<std::string> version = PackageSchema::ReadVersion(entry, *name);
            if (!version)
            {
                return version.GetError();
            }
            PackageDependency dependency{ *name, *version, GetString(entry, PackageSchema::Url), GetString(entry, PackageSchema::Revision) };
            if (Serialization::FindMember(entry, PackageSchema::Url) && !PackageSchema::IsValidAddress(dependency.url))
            {
                return Core::Error(Core::EngineText::PackageFieldInvalid, PackageSchema::Url, dependency.name);
            }
            if (!dependency.url.empty() && !PackageSchema::IsValidAddress(dependency.revision))
            {
                return Core::Error(Core::EngineText::PackageFieldInvalid, PackageSchema::Revision, dependency.name);
            }
            return dependency;
        }

        Core::Result<std::vector<PackageDependency>> ReadDependencies(const JsonValue& object)
        {
            Core::Result<std::vector<const JsonValue*>> entries = PackageSchema::ReadList(object, PackageSchema::Dependencies);
            if (!entries)
            {
                return entries.GetError();
            }
            std::vector<PackageDependency> dependencies;
            for (const JsonValue* entry : *entries)
            {
                Core::Result<PackageDependency> dependency = ReadDependency(*entry);
                if (!dependency)
                {
                    return dependency.GetError();
                }
                dependencies.push_back(std::move(*dependency));
            }
            return dependencies;
        }

        Core::Result<PackageFeature> ReadFeature(const JsonValue& entry)
        {
            Core::Result<std::string> name = PackageSchema::ReadName(GetString(entry, PackageSchema::Name));
            if (!name)
            {
                return name.GetError();
            }
            Core::Result<std::vector<PackageDependency>> dependencies = ReadDependencies(entry);
            if (!dependencies)
            {
                return dependencies.GetError();
            }
            return PackageFeature{ *name, GetString(entry, PackageSchema::Description), std::move(*dependencies) };
        }

        Core::Result<PackageManifest> ReadManifest(const std::filesystem::path& file)
        {
            Serialization::JsonDocument document;
            if (Core::Result<void> loaded = Serialization::LoadJsonFile(file, document); !loaded)
            {
                return loaded.GetError();
            }
            Core::Result<std::string> name = PackageSchema::ReadName(GetString(document, PackageSchema::Name));
            if (!name)
            {
                return name.GetError();
            }
            Core::Result<std::string> version = PackageSchema::ReadVersion(document, *name);
            if (!version)
            {
                return version.GetError();
            }
            Core::Result<std::vector<PackageDependency>> dependencies = ReadDependencies(document);
            if (!dependencies)
            {
                return dependencies.GetError();
            }
            Core::Result<std::vector<const JsonValue*>> features = PackageSchema::ReadList(document, PackageSchema::Features);
            if (!features)
            {
                return features.GetError();
            }
            PackageManifest manifest{ *name, *version, GetString(document, PackageSchema::Engine), GetString(document, PackageSchema::Description), std::move(*dependencies), {} };
            for (const JsonValue* entry : *features)
            {
                Core::Result<PackageFeature> feature = ReadFeature(*entry);
                if (!feature)
                {
                    return feature.GetError();
                }
                manifest.features.push_back(std::move(*feature));
            }
            return manifest;
        }
    }

    const PackageFeature* PackageManifest::FindFeature(const std::string& feature) const
    {
        auto it = std::ranges::find(features, feature, &PackageFeature::name);
        return it == features.end() ? nullptr : &*it;
    }

    Core::Result<PackageManifest> PackageManifest::Load(const std::filesystem::path& folder)
    {
        std::filesystem::path file = folder / PackageSchema::ManifestFileName;
        Core::Result<PackageManifest> manifest = ReadManifest(file);
        if (!manifest)
        {
            return Core::Error(Core::EngineText::PackageFileInvalid, file.generic_string(), manifest.GetError().GetText());
        }
        return manifest;
    }
}
