#include "Runtime/ProjectUpgrade.h"

#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/Version.h"
#include "Runtime/Project.h"
#include "Serialization/Json.h"

#include <algorithm>
#include <optional>
#include <system_error>
#include <vector>

namespace DeimosForge::Runtime
{
    namespace
    {
        constexpr const char* EngineVersionKey = "engineVersion";
        constexpr const char* MarkerVersionKey = "version";
        constexpr const char* MarkerBackupKey = "backup";
        constexpr const char* PartialSuffix = ".partial";
        constexpr int FirstFolderNumber = 2;
        constexpr const char* KeptEntries[] = { ProjectLayout::CacheFolder, ProjectLayout::BinariesFolder, ProjectLayout::BuildFolder, ProjectLayout::UpgradeMarkerFileName };

        struct UpgradeMarker
        {
            std::string version;
            std::filesystem::path backup;
        };

        bool IsKeptEntry(const std::filesystem::path& name)
        {
            return std::ranges::any_of(KeptEntries, [&](const char* kept) { return name == kept; });
        }

        std::filesystem::path ResolveRoot(const std::filesystem::path& directory)
        {
            std::error_code error;
            std::filesystem::path root = std::filesystem::weakly_canonical(directory, error);
            if (error)
            {
                root = directory;
            }
            return root.has_filename() ? root : root.parent_path();
        }

        std::filesystem::path FreeSibling(const std::filesystem::path& root, const std::string& name, const std::string& suffix)
        {
            std::filesystem::path sibling = root.parent_path() / (name + suffix);
            for (int number = FirstFolderNumber; std::filesystem::exists(sibling); ++number)
            {
                sibling = root.parent_path() / (name + " " + std::to_string(number) + suffix);
            }
            return sibling;
        }

        std::string VersionLabel(const std::string& version)
        {
            std::optional<Core::Version> parsed = Core::Version::Parse(version);
            return parsed ? parsed->ToString() : Core::Text(Core::EngineText::UnknownEngineVersion);
        }

        std::optional<UpgradeMarker> ReadMarker(const std::filesystem::path& root)
        {
            Serialization::JsonDocument document;
            if (!Serialization::LoadJsonFile(root / ProjectLayout::UpgradeMarkerFileName, document) || !document.IsObject())
            {
                return std::nullopt;
            }
            std::filesystem::path name = std::filesystem::path(Serialization::GetString(document, MarkerBackupKey)).filename();
            std::filesystem::path backup = root.parent_path() / name;
            if (name.empty() || !Project::IsProjectDirectory(backup))
            {
                return std::nullopt;
            }
            return UpgradeMarker{ Serialization::GetString(document, MarkerVersionKey), backup };
        }

        bool WriteMarker(const std::filesystem::path& root, const UpgradeMarker& marker)
        {
            Serialization::JsonDocument document;
            document.SetObject();
            auto& allocator = document.GetAllocator();
            Serialization::SetMember(document, MarkerVersionKey, Serialization::MakeString(marker.version, allocator), allocator);
            Serialization::SetMember(document, MarkerBackupKey, Serialization::MakeString(marker.backup.filename().string(), allocator), allocator);
            return Serialization::SaveJsonFile(root / ProjectLayout::UpgradeMarkerFileName, document);
        }

        Core::Result<void> CopyEntry(const std::filesystem::directory_entry& entry, const std::filesystem::path& target)
        {
            std::error_code error;
            switch (entry.symlink_status(error).type())
            {
            case std::filesystem::file_type::symlink:
                std::filesystem::copy_symlink(entry.path(), target, error);
                break;
            case std::filesystem::file_type::regular:
                std::filesystem::copy_file(entry.path(), target, error);
                break;
            case std::filesystem::file_type::directory:
                std::filesystem::create_directory(target, error);
                for (std::filesystem::directory_iterator it = error ? std::filesystem::directory_iterator() : std::filesystem::directory_iterator(entry.path(), error); !error && it != std::filesystem::directory_iterator(); it.increment(error))
                {
                    if (Core::Result<void> copied = CopyEntry(*it, target / it->path().filename()); !copied)
                    {
                        return copied;
                    }
                }
                break;
            case std::filesystem::file_type::socket:
            case std::filesystem::file_type::fifo:
            case std::filesystem::file_type::block:
            case std::filesystem::file_type::character:
                break;
            default:
                error = error ? error : std::make_error_code(std::errc::not_supported);
                break;
            }
            if (error)
            {
                return Core::Error(Core::EngineText::ProjectCopyFailed, entry.path().generic_string(), error.message());
            }
            return {};
        }

        Core::Result<std::vector<std::filesystem::path>> ListProjectEntries(const std::filesystem::path& root)
        {
            std::vector<std::filesystem::path> names;
            std::error_code error;
            for (std::filesystem::directory_iterator it(root, error); !error && it != std::filesystem::directory_iterator(); it.increment(error))
            {
                if (!IsKeptEntry(it->path().filename()))
                {
                    names.push_back(it->path().filename());
                }
            }
            if (error)
            {
                return Core::Error(Core::EngineText::ProjectCopyFailed, root.generic_string(), error.message());
            }
            return names;
        }

        Core::Result<void> CopyProject(const std::filesystem::path& source, const std::filesystem::path& target)
        {
            Core::Result<std::vector<std::filesystem::path>> names = ListProjectEntries(source);
            if (!names)
            {
                return names.GetError();
            }
            std::error_code error;
            std::filesystem::create_directory(target, error);
            if (error)
            {
                return Core::Error(Core::EngineText::ProjectCopyFailed, target.generic_string(), error.message());
            }
            for (const std::filesystem::path& name : *names)
            {
                if (Core::Result<void> copied = CopyEntry(std::filesystem::directory_entry(source / name, error), target / name); !copied)
                {
                    std::filesystem::remove_all(target, error);
                    return copied;
                }
            }
            return {};
        }

        Core::Result<void> MoveProjectEntries(const std::filesystem::path& source, const std::filesystem::path& target)
        {
            Core::Result<std::vector<std::filesystem::path>> names = ListProjectEntries(source);
            if (!names)
            {
                return names.GetError();
            }
            std::error_code error;
            for (const std::filesystem::path& name : *names)
            {
                std::filesystem::rename(source / name, target / name, error);
                if (error)
                {
                    return Core::Error(Core::EngineText::ProjectMoveFailed, (source / name).generic_string(), error.message());
                }
            }
            return {};
        }

        Core::Result<std::filesystem::path> CreateBackup(const std::filesystem::path& root, const std::string& version)
        {
            std::string name = Core::Text(Core::EngineText::ProjectBackupFolder, root.filename().string(), VersionLabel(version));
            std::filesystem::path partial = FreeSibling(root, name, PartialSuffix);
            if (Core::Result<void> copied = CopyProject(root, partial); !copied)
            {
                return copied.GetError();
            }
            std::filesystem::path backup = FreeSibling(root, name, "");
            std::error_code error;
            std::filesystem::rename(partial, backup, error);
            if (error)
            {
                std::error_code ignored;
                std::filesystem::remove_all(partial, ignored);
                return Core::Error(Core::EngineText::ProjectMoveFailed, partial.generic_string(), error.message());
            }
            return backup;
        }

        Core::Result<void> RunMigrations(const std::filesystem::path& root, const std::string& version, std::span<const ProjectMigration> migrations)
        {
            Project project;
            if (Core::Result<void> opened = project.Open(root); !opened)
            {
                return opened;
            }
            Core::Version current = Core::Version::Parse(version).value_or(Core::Version());
            for (const ProjectMigration& migration : migrations)
            {
                if (migration.version <= current)
                {
                    continue;
                }
                if (Core::Result<void> migrated = migration.run(project); !migrated)
                {
                    return migrated;
                }
            }
            if (!project.StampEngineVersion())
            {
                return Core::Error(Core::EngineText::ProjectWriteFailed);
            }
            return {};
        }

        Core::Result<void> ReplaceContents(const std::filesystem::path& root, const std::filesystem::path& staged, const std::filesystem::path& replaced)
        {
            std::error_code error;
            std::filesystem::create_directory(replaced, error);
            if (error)
            {
                return Core::Error(Core::EngineText::ProjectMoveFailed, replaced.generic_string(), error.message());
            }
            if (Core::Result<void> moved = MoveProjectEntries(root, replaced); !moved)
            {
                return moved;
            }
            return MoveProjectEntries(staged, root);
        }
    }

    Core::Result<ProjectVersionStatus> ProjectUpgrade::Inspect(const std::filesystem::path& directory)
    {
        std::filesystem::path root = ResolveRoot(directory);
        Serialization::JsonDocument document;
        Core::Result<void> loaded = Serialization::LoadJsonFile(root / Project::FileName, document);
        if (loaded && !document.IsObject())
        {
            loaded = Core::Error(Core::EngineText::ProjectInvalid);
        }
        std::string version = loaded ? Serialization::GetString(document, EngineVersionKey) : std::string();
        if (std::optional<UpgradeMarker> marker = ReadMarker(root); marker && (!loaded || marker->version == version))
        {
            return ProjectVersionStatus{ ProjectCompatibility::Interrupted, VersionLabel(marker->version), marker->backup };
        }
        if (!loaded)
        {
            return loaded.GetError();
        }
        ProjectVersionStatus status{ ProjectCompatibility::Older, VersionLabel(version), {} };
        if (std::optional<Core::Version> parsed = Core::Version::Parse(version))
        {
            Core::Version engine = Core::Version::Engine();
            if (parsed->IsCompatibleWith(engine))
            {
                status.compatibility = ProjectCompatibility::Compatible;
            }
            else if (*parsed > engine)
            {
                status.compatibility = ProjectCompatibility::Newer;
            }
        }
        return status;
    }

    Core::Result<void> ProjectUpgrade::RequireCompatible(const std::filesystem::path& directory)
    {
        Core::Result<ProjectVersionStatus> status = Inspect(directory);
        if (!status)
        {
            return status.GetError();
        }
        switch (status->compatibility)
        {
        case ProjectCompatibility::Older:
            return Core::Error(Core::EngineText::ProjectNeedsUpgrade, status->version, Core::EngineVersion);
        case ProjectCompatibility::Newer:
            return Core::Error(Core::EngineText::ProjectNeedsNewerEngine, status->version, Core::EngineVersion);
        case ProjectCompatibility::Interrupted:
            return Core::Error(Core::EngineText::ProjectUpgradeInterrupted, status->backup.generic_string());
        case ProjectCompatibility::Compatible:
            break;
        }
        return {};
    }

    Core::Result<std::filesystem::path> ProjectUpgrade::Upgrade(const std::filesystem::path& directory, std::span<const ProjectMigration> migrations)
    {
        Core::Result<ProjectVersionStatus> status = Inspect(directory);
        if (!status)
        {
            return status.GetError();
        }
        if (status->compatibility != ProjectCompatibility::Older)
        {
            Core::Result<void> compatible = RequireCompatible(directory);
            return compatible ? Core::Error(Core::EngineText::ProjectAlreadyUpgraded, Core::EngineVersion) : compatible.GetError();
        }
        std::filesystem::path root = ResolveRoot(directory);
        Serialization::JsonDocument document;
        if (Core::Result<void> loaded = Serialization::LoadJsonFile(root / Project::FileName, document); !loaded)
        {
            return loaded.GetError();
        }
        std::string version = Serialization::GetString(document, EngineVersionKey);
        Core::Result<std::filesystem::path> backup = CreateBackup(root, version);
        if (!backup)
        {
            return Core::Error(Core::EngineText::ProjectBackupFailed, backup.GetError().GetText());
        }
        if (!WriteMarker(root, { version, *backup }))
        {
            return Core::Error(Core::EngineText::ProjectBackupFailed, Core::Text(Core::EngineText::ProjectWriteFailed));
        }
        if (Core::Result<void> migrated = RunMigrations(root, version, migrations); !migrated)
        {
            return Core::Error(Core::EngineText::ProjectUpgradeFailed, migrated.GetError().GetText());
        }
        std::error_code ignored;
        std::filesystem::remove(root / ProjectLayout::UpgradeMarkerFileName, ignored);
        return backup;
    }

    Core::Result<std::filesystem::path> ProjectUpgrade::Restore(const std::filesystem::path& directory)
    {
        std::filesystem::path root = ResolveRoot(directory);
        std::optional<UpgradeMarker> marker = ReadMarker(root);
        if (!marker)
        {
            return Core::Error(Core::EngineText::ProjectBackupMissing);
        }
        std::string name = Core::Text(Core::EngineText::ProjectReplacedFolder, root.filename().string(), VersionLabel(marker->version));
        std::filesystem::path staged = FreeSibling(root, name, PartialSuffix);
        if (Core::Result<void> copied = CopyProject(marker->backup, staged); !copied)
        {
            return Core::Error(Core::EngineText::ProjectRestoreFailed, copied.GetError().GetText());
        }
        std::filesystem::path replaced = FreeSibling(root, name, "");
        Core::Result<void> restored = ReplaceContents(root, staged, replaced);
        std::error_code error;
        std::filesystem::remove_all(staged, error);
        if (!restored)
        {
            return Core::Error(Core::EngineText::ProjectRestoreFailed, restored.GetError().GetText());
        }
        std::filesystem::remove(root / ProjectLayout::UpgradeMarkerFileName, error);
        if (error)
        {
            return Core::Error(Core::EngineText::ProjectRestoreFailed, error.message());
        }
        return replaced;
    }
}
