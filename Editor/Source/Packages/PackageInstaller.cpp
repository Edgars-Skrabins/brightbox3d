#include "Packages/PackageInstaller.h"

#include "Packages/GitPackages.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/PackageCheck.h"
#include "Runtime/PackageManifest.h"
#include "Runtime/PackageSchema.h"
#include "Runtime/ProjectPackages.h"

#include <algorithm>
#include <functional>
#include <map>
#include <utility>
#include <vector>

namespace DeimosForge::Editor::PackageInstaller
{
    namespace
    {
        constexpr char RevisionSeparator = '#';

        using Changed = Core::Result<void, EditorError>;

        EditorError Refuse(const Core::Error& error)
        {
            return EditorError(EditorText::PackageChangeRefused, error.GetText());
        }

        std::pair<std::string, std::string> SplitFeature(const std::string& name)
        {
            size_t separator = name.find(Runtime::PackageSchema::FeatureSeparator);
            return separator == std::string::npos ? std::pair(name, std::string()) : std::pair(name.substr(0, separator), name.substr(separator + 1));
        }

        class PackageChange
        {
        public:
            PackageChange(std::filesystem::path root, Runtime::ProjectPackages packages) : m_root(std::move(root)), m_before(packages), m_packages(std::move(packages)) {}
            ~PackageChange()
            {
                if (m_downloads > 0)
                {
                    static_cast<void>(GitPackages::Remove(m_root, GitPackages::StagingFolder));
                }
            }

            PackageChange(const PackageChange&) = delete;
            PackageChange& operator=(const PackageChange&) = delete;

            Changed Add(const std::string& address)
            {
                if (size_t separator = address.rfind(RevisionSeparator); separator != std::string::npos)
                {
                    return AddGit(address.substr(0, separator), address.substr(separator + 1));
                }
                auto [name, feature] = SplitFeature(address);
                const Runtime::ProjectPackage* existing = m_packages.Find(name);
                if (!existing && Runtime::EnginePackages::IsEnginePackage(name))
                {
                    m_packages.Set({ .name = name });
                    existing = m_packages.Find(name);
                }
                if (!existing)
                {
                    return AddFolder(address);
                }
                return feature.empty() ? Refresh(*existing) : AddFeature(*existing, feature);
            }

            Changed Remove(const std::string& address)
            {
                auto [name, feature] = SplitFeature(address);
                const Runtime::ProjectPackage* existing = m_packages.Find(name);
                if (!existing || (!feature.empty() && !existing->HasFeature(feature)))
                {
                    return EditorError(EditorText::PackageNotInProject, address);
                }
                if (feature.empty())
                {
                    m_packages.Remove(name);
                    return {};
                }
                Runtime::ProjectPackage package = *existing;
                std::erase(package.features, feature);
                m_packages.Set(std::move(package));
                return {};
            }

            Changed AddNeeded()
            {
                for (size_t index = 0; index < m_packages.GetAll().size(); ++index)
                {
                    const Runtime::ProjectPackage package = m_packages.GetAll()[index];
                    Core::Result<Runtime::PackageManifest> manifest = Runtime::PackageManifest::Load(GetFolder(package));
                    if (!manifest)
                    {
                        continue;
                    }
                    for (const Runtime::PackageDependency& needed : Runtime::PackageCheck::LoadedPackage{ package, *manifest }.GetDependencies())
                    {
                        if (Changed added = AddNeeded(needed); !added)
                        {
                            return added;
                        }
                    }
                }
                return {};
            }

            Changed Apply()
            {
                if (Changed checked = Check(); !checked)
                {
                    return checked;
                }
                for (const auto& [name, folder] : m_staged)
                {
                    if (Changed installed = GitPackages::Install(m_root, folder, name); !installed)
                    {
                        return installed;
                    }
                }
                if (Core::Result<void> saved = m_packages.Save(m_root); !saved)
                {
                    return Refuse(saved.GetError());
                }
                for (const Runtime::ProjectPackage& package : m_before.GetAll())
                {
                    const Runtime::ProjectPackage* kept = m_packages.Find(package.name);
                    bool isUnused = package.source == Runtime::PackageSource::Git && (!kept || kept->source != Runtime::PackageSource::Git);
                    if (Changed removed = isUnused ? GitPackages::Remove(m_root, package.name) : Changed(); !removed)
                    {
                        return removed;
                    }
                }
                return {};
            }

        private:
            std::filesystem::path GetFolder(const Runtime::ProjectPackage& package) const
            {
                auto staged = m_staged.find(package.name);
                return staged == m_staged.end() ? package.GetFolder(m_root) : staged->second;
            }

            Changed Refresh(const Runtime::ProjectPackage& existing)
            {
                return existing.source == Runtime::PackageSource::Folder ? AddFolder(existing.path) : Changed();
            }

            Changed AddFeature(Runtime::ProjectPackage package, const std::string& feature)
            {
                if (!package.HasFeature(feature))
                {
                    package.features.push_back(feature);
                }
                m_packages.Set(std::move(package));
                return {};
            }

            Changed AddFolder(const std::string& path)
            {
                std::filesystem::path folder = (m_root / path).lexically_normal();
                if (!std::filesystem::exists(folder / Runtime::PackageSchema::ManifestFileName))
                {
                    return EditorError(EditorText::PackageNotFound, path, folder.generic_string());
                }
                std::filesystem::path relative = folder.lexically_relative(m_root);
                return AddSource(folder, { .source = Runtime::PackageSource::Folder, .path = (relative.empty() ? folder : relative).generic_string() });
            }

            Changed AddGit(const std::string& url, const std::string& revision)
            {
                if (m_downloads == 0)
                {
                    if (Changed cleared = GitPackages::Remove(m_root, GitPackages::StagingFolder); !cleared)
                    {
                        return cleared;
                    }
                }
                std::filesystem::path folder = GitPackages::GetFolder(m_root) / GitPackages::StagingFolder / std::to_string(m_downloads++);
                Core::Result<std::string, EditorError> commit = GitPackages::Download(url, revision, folder);
                if (!commit)
                {
                    return commit.GetError();
                }
                return AddSource(folder, { .source = Runtime::PackageSource::Git, .url = url, .commit = *commit });
            }

            Changed AddSource(const std::filesystem::path& folder, Runtime::ProjectPackage package)
            {
                Core::Result<Runtime::PackageManifest> manifest = Runtime::PackageManifest::Load(folder);
                if (!manifest)
                {
                    return Refuse(manifest.GetError());
                }
                package.name = manifest->name;
                package.version = manifest->version;
                if (const Runtime::ProjectPackage* existing = m_packages.Find(package.name))
                {
                    package.features = existing->features;
                }
                m_staged.erase(package.name);
                if (package.source == Runtime::PackageSource::Git)
                {
                    m_staged[package.name] = folder;
                }
                m_packages.Set(std::move(package));
                return {};
            }

            Changed AddNeeded(const Runtime::PackageDependency& needed)
            {
                if (m_packages.Find(needed.name))
                {
                    return {};
                }
                if (Runtime::EnginePackages::IsEnginePackage(needed.name))
                {
                    m_packages.Set({ .name = needed.name });
                    return {};
                }
                if (needed.url.empty())
                {
                    return {};
                }
                if (Changed added = AddGit(needed.url, needed.revision); !added)
                {
                    return added;
                }
                return m_packages.Find(needed.name) ? Changed() : EditorError(EditorText::NeededPackageDiffers, needed.url, needed.name);
            }

            Changed Check() const
            {
                std::vector<std::string> known;
                for (const Core::Error& error : Runtime::PackageCheck::CheckProject(m_root, m_before))
                {
                    known.push_back(error.GetText());
                }
                std::string problems;
                for (const Core::Error& error : Runtime::PackageCheck::CheckProject(m_root, m_packages, m_staged))
                {
                    if (std::string text = error.GetText(); std::ranges::find(known, text) == known.end())
                    {
                        problems += (problems.empty() ? "" : "\n") + text;
                    }
                }
                return problems.empty() ? Changed() : EditorError(EditorText::PackageChangeRefused, problems);
            }

            std::filesystem::path m_root;
            Runtime::ProjectPackages m_before;
            Runtime::ProjectPackages m_packages;
            std::map<std::string, std::filesystem::path> m_staged;
            size_t m_downloads = 0;
        };

        Changed Change(const std::filesystem::path& projectRoot, const std::function<Changed(PackageChange&)>& edit)
        {
            std::filesystem::path root = std::filesystem::absolute(projectRoot).lexically_normal();
            Core::Result<Runtime::ProjectPackages> packages = Runtime::ProjectPackages::Load(root);
            if (!packages)
            {
                return Refuse(packages.GetError());
            }
            PackageChange change(root, std::move(*packages));
            Changed edited = edit(change);
            return edited ? change.Apply() : edited;
        }
    }

    Core::Result<void, EditorError> Add(const std::filesystem::path& projectRoot, const std::string& address)
    {
        return Change(projectRoot, [&](PackageChange& change)
        {
            Changed added = change.Add(address);
            return added ? change.AddNeeded() : added;
        });
    }

    Core::Result<void, EditorError> Remove(const std::filesystem::path& projectRoot, const std::string& name)
    {
        return Change(projectRoot, [&](PackageChange& change) { return change.Remove(name); });
    }
}
