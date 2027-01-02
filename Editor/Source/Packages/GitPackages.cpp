#include "Packages/GitPackages.h"

#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Core/StringUtils.h"
#include "Runtime/PackageSchema.h"
#include "Runtime/ProjectLayout.h"
#include "Runtime/ProjectPackages.h"

#include <initializer_list>
#include <optional>
#include <system_error>

namespace DeimosForge::Editor::GitPackages
{
    namespace
    {
        constexpr const char* GitProgram = "git";
        constexpr const char* NoPrompt = "GIT_TERMINAL_PROMPT=0";
        constexpr const char* HeadFile = ".git/HEAD";
        constexpr const char* CommitSuffix = "^{commit}";
        constexpr const char* RevisionPrefixes[] = { "refs/tags/", "refs/remotes/origin/", "" };

        Core::ProcessResult RunGit(std::vector<std::string> arguments, const std::filesystem::path& folder = {})
        {
            arguments.insert(arguments.begin(), GitProgram);
            std::vector<std::string> environment = Core::Process::CurrentEnvironment();
            environment.insert(environment.begin(), NoPrompt);
            return Core::Process::Run(arguments, folder, nullptr, Core::ProcessConsole::Default, environment);
        }

        std::optional<std::string> FindCommit(const std::filesystem::path& folder, const std::string& revision)
        {
            for (const char* prefix : RevisionPrefixes)
            {
                Core::ProcessResult found = RunGit({ "rev-parse", "--verify", "--quiet", "--end-of-options", prefix + revision + CommitSuffix }, folder);
                if (found.exitCode == 0)
                {
                    return Core::Trim(found.output);
                }
            }
            return std::nullopt;
        }
    }

    std::filesystem::path GetFolder(const std::filesystem::path& projectRoot)
    {
        return projectRoot / Runtime::ProjectLayout::CacheFolder / Runtime::PackageSchema::DownloadsFolder;
    }

    Core::Result<std::string, EditorError> Download(const std::string& url, const std::string& revision, const std::filesystem::path& folder)
    {
        if (!Runtime::PackageSchema::IsValidAddress(url) || !Runtime::PackageSchema::IsValidAddress(revision))
        {
            return EditorError(EditorText::GitAddressInvalid, url, revision);
        }
        Core::FileSystem::EnsureDirectory(folder.parent_path());
        Core::ProcessResult cloned = RunGit({ "clone", "--quiet", "--no-checkout", "--", url, folder.string() });
        if (!cloned.started)
        {
            return EditorError(EditorText::GitNotFound);
        }
        if (cloned.exitCode != 0)
        {
            return EditorError(EditorText::GitDownloadFailed, url, Core::Trim(cloned.output));
        }
        std::optional<std::string> commit = FindCommit(folder, revision);
        if (!commit && RunGit({ "fetch", "--quiet", "--", "origin", revision }, folder).exitCode == 0)
        {
            commit = FindCommit(folder, revision);
        }
        if (!commit)
        {
            return EditorError(EditorText::GitRevisionNotFound, url, revision);
        }
        if (Core::ProcessResult checkedOut = RunGit({ "checkout", "--quiet", "--detach", *commit }, folder); checkedOut.exitCode != 0)
        {
            return EditorError(EditorText::GitDownloadFailed, url, Core::Trim(checkedOut.output));
        }
        return *commit;
    }

    Core::Result<void, EditorError> Remove(const std::filesystem::path& projectRoot, const std::string& name)
    {
        std::error_code error;
        std::filesystem::path expected = GetFolder(std::filesystem::weakly_canonical(projectRoot, error));
        std::filesystem::path packages = std::filesystem::weakly_canonical(GetFolder(projectRoot), error);
        std::filesystem::path folder = (packages / name).lexically_normal();
        if (error || packages != expected || folder.parent_path() != packages || !folder.has_filename())
        {
            return EditorError(EditorText::PackageFolderUnsafe, folder.generic_string());
        }
        std::filesystem::remove_all(folder, error);
        if (error)
        {
            return EditorError(EditorText::PackageFolderFailed, folder.generic_string(), error.message());
        }
        return {};
    }

    Core::Result<void, EditorError> Install(const std::filesystem::path& projectRoot, const std::filesystem::path& downloaded, const std::string& name)
    {
        if (Core::Result<void, EditorError> removed = Remove(projectRoot, name); !removed)
        {
            return removed;
        }
        std::error_code error;
        std::filesystem::path folder = GetFolder(projectRoot) / name;
        std::filesystem::rename(downloaded, folder, error);
        if (error)
        {
            return EditorError(EditorText::PackageFolderFailed, folder.generic_string(), error.message());
        }
        return {};
    }

    Core::Result<void, EditorError> Restore(const std::filesystem::path& projectRoot, const Runtime::ProjectPackage& package)
    {
        if (Core::Result<void, EditorError> removed = Remove(projectRoot, StagingFolder); !removed)
        {
            return removed;
        }
        std::filesystem::path staged = GetFolder(projectRoot) / StagingFolder;
        Core::Result<std::string, EditorError> commit = Download(package.url, package.commit, staged);
        Core::Result<void, EditorError> installed = commit ? Install(projectRoot, staged, package.name) : commit.GetError();
        if (!installed)
        {
            static_cast<void>(Remove(projectRoot, StagingFolder));
        }
        return installed;
    }

    bool IsDownloaded(const std::filesystem::path& projectRoot, const Runtime::ProjectPackage& package)
    {
        std::optional<std::string> head = Core::FileSystem::ReadText(GetFolder(projectRoot) / package.name / HeadFile);
        return head && Core::Trim(*head) == package.commit;
    }
}
