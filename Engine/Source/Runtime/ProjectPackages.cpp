#include "Runtime/ProjectPackages.h"

#include "Core/EngineText.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/PackageSchema.h"
#include "Runtime/ProjectLayout.h"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace DeimosForge::Runtime
{
    using Serialization::GetString;
    using Serialization::JsonValue;

    namespace
    {
        constexpr const char* SourceNames[] = { "Engine", "Folder", "Git" };
        static_assert(std::size(SourceNames) == static_cast<size_t>(PackageSource::Count));

        constexpr size_t CommitLength = 40;
        constexpr std::string_view CommitCharacters = "0123456789abcdef";

        bool IsCommit(const std::string& text)
        {
            return text.size() == CommitLength && text.find_first_not_of(CommitCharacters) == std::string::npos;
        }

        Core::Result<std::vector<std::string>> ReadFeatures(const JsonValue& entry)
        {
            std::vector<std::string> features;
            const JsonValue* list = Serialization::FindMember(entry, PackageSchema::Features);
            if (!list)
            {
                return features;
            }
            if (!list->IsArray())
            {
                return Core::Error(Core::EngineText::PackageListInvalid, PackageSchema::Features);
            }
            for (const JsonValue& value : list->GetArray())
            {
                Core::Result<std::string> feature = PackageSchema::ReadName(value.IsString() ? value.GetString() : "");
                if (!feature)
                {
                    return feature.GetError();
                }
                features.push_back(std::move(*feature));
            }
            return features;
        }

        Core::Result<void> CheckFields(const ProjectPackage& package)
        {
            const char* invalid = nullptr;
            if (package.source == PackageSource::Folder && package.path.empty())
            {
                invalid = PackageSchema::Path;
            }
            if (package.source == PackageSource::Git && !PackageSchema::IsValidAddress(package.url))
            {
                invalid = PackageSchema::Url;
            }
            if (package.source == PackageSource::Git && !IsCommit(package.commit))
            {
                invalid = PackageSchema::Commit;
            }
            if (package.source != PackageSource::Engine && package.version.empty())
            {
                invalid = PackageSchema::Version;
            }
            return invalid ? Core::Result<void>(Core::Error(Core::EngineText::PackageFieldInvalid, invalid, package.name)) : Core::Result<void>();
        }

        Core::Result<ProjectPackage> ReadPackage(const JsonValue& entry)
        {
            ProjectPackage package;
            Core::Result<std::string> name = PackageSchema::ReadName(GetString(entry, PackageSchema::Name));
            if (!name)
            {
                return name.GetError();
            }
            package.name = std::move(*name);
            auto source = std::ranges::find(SourceNames, GetString(entry, PackageSchema::Source));
            if (source == std::end(SourceNames))
            {
                return Core::Error(Core::EngineText::PackageFieldInvalid, PackageSchema::Source, package.name);
            }
            package.source = static_cast<PackageSource>(source - std::begin(SourceNames));
            Core::Result<std::vector<std::string>> features = ReadFeatures(entry);
            if (!features)
            {
                return features.GetError();
            }
            package.features = std::move(*features);
            Core::Result<std::string> version = PackageSchema::ReadVersion(entry, package.name);
            if (!version)
            {
                return version.GetError();
            }
            package.version = std::move(*version);
            package.path = GetString(entry, PackageSchema::Path);
            package.url = GetString(entry, PackageSchema::Url);
            package.commit = GetString(entry, PackageSchema::Commit);
            if (Core::Result<void> checked = CheckFields(package); !checked)
            {
                return checked.GetError();
            }
            return package;
        }

        Core::Result<std::vector<ProjectPackage>> ReadPackages(const std::filesystem::path& file)
        {
            Serialization::JsonDocument document;
            if (Core::Result<void> loaded = Serialization::LoadJsonFile(file, document); !loaded)
            {
                return loaded.GetError();
            }
            if (!Serialization::FindMember(document, PackageSchema::Packages))
            {
                return Core::Error(Core::EngineText::PackageListInvalid, PackageSchema::Packages);
            }
            if (Serialization::GetNumber(document, PackageSchema::Version) != PackageSchema::CurrentVersion)
            {
                return Core::Error(Core::EngineText::PackageFormatUnknown);
            }
            Core::Result<std::vector<const JsonValue*>> entries = PackageSchema::ReadList(document, PackageSchema::Packages);
            if (!entries)
            {
                return entries.GetError();
            }
            std::vector<ProjectPackage> packages;
            for (const JsonValue* entry : *entries)
            {
                Core::Result<ProjectPackage> package = ReadPackage(*entry);
                if (!package)
                {
                    return package.GetError();
                }
                packages.push_back(std::move(*package));
            }
            return packages;
        }

        JsonValue WritePackage(const ProjectPackage& package, Serialization::JsonAllocator& allocator)
        {
            JsonValue entry(rapidjson::kObjectType);
            auto addText = [&](const char* key, const std::string& text)
            {
                if (!text.empty())
                {
                    Serialization::SetMember(entry, key, Serialization::MakeString(text, allocator), allocator);
                }
            };
            addText(PackageSchema::Name, package.name);
            addText(PackageSchema::Source, PackageSourceName(package.source));
            addText(PackageSchema::Path, package.path);
            addText(PackageSchema::Url, package.url);
            addText(PackageSchema::Commit, package.commit);
            addText(PackageSchema::Version, package.version);
            if (!package.features.empty())
            {
                JsonValue features(rapidjson::kArrayType);
                for (const std::string& feature : package.features)
                {
                    features.PushBack(Serialization::MakeString(feature, allocator), allocator);
                }
                Serialization::SetMember(entry, PackageSchema::Features, std::move(features), allocator);
            }
            return entry;
        }
    }

    const char* PackageSourceName(PackageSource source)
    {
        return SourceNames[static_cast<size_t>(source)];
    }

    bool ProjectPackage::HasFeature(const std::string& feature) const
    {
        return std::ranges::find(features, feature) != features.end();
    }

    std::filesystem::path ProjectPackage::GetFolder(const std::filesystem::path& projectRoot) const
    {
        switch (source)
        {
        case PackageSource::Folder:
            return (projectRoot / path).lexically_normal();
        case PackageSource::Git:
            return projectRoot / ProjectLayout::CacheFolder / PackageSchema::DownloadsFolder / name;
        default:
            return EnginePackages::GetDirectory() / name;
        }
    }

    Core::Result<ProjectPackages> ProjectPackages::Load(const std::filesystem::path& projectRoot)
    {
        std::filesystem::path file = projectRoot / PackageSchema::ProjectFileName;
        if (!std::filesystem::exists(file))
        {
            return ProjectPackages();
        }
        Core::Result<std::vector<ProjectPackage>> packages = ReadPackages(file);
        if (!packages)
        {
            return Core::Error(Core::EngineText::PackageFileInvalid, file.generic_string(), packages.GetError().GetText());
        }
        return ProjectPackages(std::move(*packages));
    }

    Core::Result<void> ProjectPackages::Save(const std::filesystem::path& projectRoot) const
    {
        Serialization::JsonDocument document;
        document.SetObject();
        auto& allocator = document.GetAllocator();
        JsonValue packages(rapidjson::kArrayType);
        for (const ProjectPackage& package : m_packages)
        {
            packages.PushBack(WritePackage(package, allocator), allocator);
        }
        Serialization::SetMember(document, PackageSchema::Version, JsonValue(PackageSchema::CurrentVersion), allocator);
        Serialization::SetMember(document, PackageSchema::Packages, std::move(packages), allocator);
        std::filesystem::path file = projectRoot / PackageSchema::ProjectFileName;
        if (!Serialization::SaveJsonFile(file, document))
        {
            return Core::Error(Core::EngineText::PackageFileInvalid, file.generic_string(), Core::Text(Core::EngineText::CannotWriteFile));
        }
        return {};
    }

    const ProjectPackage* ProjectPackages::Find(const std::string& name) const
    {
        auto it = std::ranges::find(m_packages, name, &ProjectPackage::name);
        return it == m_packages.end() ? nullptr : &*it;
    }

    void ProjectPackages::Set(ProjectPackage package)
    {
        auto it = std::ranges::find(m_packages, package.name, &ProjectPackage::name);
        if (it == m_packages.end())
        {
            m_packages.push_back(std::move(package));
            return;
        }
        *it = std::move(package);
    }

    void ProjectPackages::Remove(const std::string& name)
    {
        std::erase_if(m_packages, [&](const ProjectPackage& package) { return package.name == name; });
    }
}
