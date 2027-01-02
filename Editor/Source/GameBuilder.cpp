#include "GameBuilder.h"

#include "Assets/AssetDatabase.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/SharedLibrary.h"
#include "Core/StringUtils.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/EngineStamp.h"
#include "Runtime/GameManifest.h"
#include "Runtime/GameSources.h"

#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr const char* StagingSuffix = ".staging";
        constexpr const char* PreviousSuffix = ".previous";

        std::filesystem::path WithSuffix(std::filesystem::path path, const char* suffix)
        {
            path += suffix;
            return path;
        }

        Core::Result<void, EditorError> CopyPath(const std::filesystem::path& from, const std::filesystem::path& to)
        {
            std::error_code code;
            if (std::filesystem::is_directory(from))
            {
                std::filesystem::create_directories(to, code);
                std::filesystem::copy(from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, code);
            }
            else
            {
                std::filesystem::create_directories(to.parent_path(), code);
                std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, code);
            }
            if (code)
            {
                return EditorError(EditorText::CopyFailed, from.generic_string(), code.message());
            }
            return {};
        }

        Core::Result<void, EditorError> StageGame(const Runtime::Project& project, const std::filesystem::path& output)
        {
            std::filesystem::path engineBinaries = Core::FileSystem::ExecutableDirectory();
            std::filesystem::path executable = output / Runtime::BuildLayout::PlayerExecutableFileName(project.GetGameModuleName());
            std::vector<std::pair<std::filesystem::path, std::filesystem::path>> copies = {
                { engineBinaries / Runtime::BuildLayout::PlayerExecutableFileName(), executable },
                { engineBinaries / Runtime::BuildLayout::EngineLibraryFileName(), output / Runtime::BuildLayout::EngineLibraryFileName() },
                { Core::FileSystem::EngineContentDirectory(), Runtime::BuildLayout::GetEngineContentDirectory(output) }
            };
            for (const Runtime::EnginePackages::Module& module : Runtime::EnginePackages::GetAddedModules(project.GetPackages()))
            {
                std::string library = Core::SharedLibrary::PlatformFileName(module.library);
                copies.emplace_back(engineBinaries / library, output / library);
                if (std::filesystem::path content = Core::FileSystem::PackageContentDirectory(module.package); module.feature.empty() && std::filesystem::exists(content))
                {
                    copies.emplace_back(content, Runtime::BuildLayout::GetPackageContentDirectory(output, module.package));
                }
            }
            for (const std::filesystem::path& cooked : Assets::AssetDatabase::Get().GetCookedFiles())
            {
                copies.emplace_back(cooked, Runtime::BuildLayout::GetCookedDirectory(output) / cooked.filename());
            }
            for (const std::filesystem::path& library : Runtime::BuildLayout::FindSystemLibraries(engineBinaries))
            {
                copies.emplace_back(library, output / library.filename());
            }
            if (std::filesystem::path licenses = engineBinaries / Runtime::BuildLayout::LicensesFileName; std::filesystem::exists(licenses))
            {
                copies.emplace_back(licenses, output / Runtime::BuildLayout::LicensesFileName);
            }
            bool hasGameCode = Runtime::GameSources::HasSources(project);
            if (hasGameCode)
            {
                copies.emplace_back(project.GetGameModulePath(), Runtime::BuildLayout::GetGameModulePath(output, project.GetGameModuleName()));
            }
            for (const auto& [from, to] : copies)
            {
                if (Core::Result<void, EditorError> copied = CopyPath(from, to); !copied)
                {
                    return copied;
                }
            }
            std::error_code code;
            std::filesystem::permissions(executable, std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec, std::filesystem::perm_options::add, code);

            Runtime::GameManifest manifest;
            manifest.AssignFromProject(project);
            if (!hasGameCode)
            {
                manifest.gameModule.clear();
            }
            if (!manifest.Save(Runtime::BuildLayout::GetManifestPath(output)))
            {
                return EditorError(EditorText::ManifestWriteFailed);
            }
            return {};
        }

        std::set<std::string> ListFiles(const std::filesystem::path& folder)
        {
            std::set<std::string> files;
            std::error_code code;
            for (std::filesystem::recursive_directory_iterator it(folder, code), end; !code && it != end; it.increment(code))
            {
                if (!it->is_directory())
                {
                    files.insert(it->path().lexically_relative(folder).generic_string());
                }
            }
            return files;
        }

        Core::Result<void, EditorError> WriteBuiltFiles(const std::filesystem::path& output)
        {
            std::string text;
            for (const std::string& file : ListFiles(output))
            {
                text += file + "\n";
            }
            if (!Core::FileSystem::WriteText(output / Runtime::BuildLayout::BuiltFilesFileName, text + Runtime::BuildLayout::BuiltFilesFileName + "\n"))
            {
                return EditorError(EditorText::CopyFailed, Runtime::BuildLayout::BuiltFilesFileName, output.generic_string());
            }
            return {};
        }

        std::set<std::string> FindAddedFiles(const std::filesystem::path& output)
        {
            std::set<std::string> files = ListFiles(output);
            std::optional<std::string> built = Core::FileSystem::ReadText(output / Runtime::BuildLayout::BuiltFilesFileName);
            if (!built)
            {
                std::erase_if(files, [](const std::string& file) { return file != Runtime::BuildLayout::CrashLogFileName; });
                return files;
            }
            for (const std::string& file : Core::Split(*built, '\n'))
            {
                files.erase(Core::Trim(file));
            }
            return files;
        }

        Core::Result<void, EditorError> KeepAddedFiles(const std::filesystem::path& output, const std::filesystem::path& staging)
        {
            for (const std::string& file : FindAddedFiles(output))
            {
                if (std::filesystem::exists(staging / file))
                {
                    continue;
                }
                if (Core::Result<void, EditorError> copied = CopyPath(output / file, staging / file); !copied)
                {
                    return copied;
                }
            }
            return {};
        }

        Core::Result<void, EditorError> ReplaceOutput(const std::filesystem::path& staging, const std::filesystem::path& output)
        {
            std::filesystem::path previous = WithSuffix(output, PreviousSuffix);
            std::error_code code;
            std::filesystem::remove_all(previous, code);
            if (std::filesystem::exists(output))
            {
                std::filesystem::rename(output, previous, code);
                if (code)
                {
                    return EditorError(EditorText::BuildReplaceFailed, output.generic_string(), code.message());
                }
            }
            std::filesystem::rename(staging, output, code);
            if (code)
            {
                std::string message = code.message();
                std::filesystem::rename(previous, output, code);
                return EditorError(EditorText::BuildReplaceFailed, output.generic_string(), message);
            }
            std::filesystem::remove_all(previous, code);
            return {};
        }
    }

    std::filesystem::path GameBuilder::DefaultOutput(EditorContext& context)
    {
        return context.GetProjectService().GetProject().GetBuildDirectory() / Runtime::BuildLayout::PlatformFolderName();
    }

    Core::Result<void, EditorError> GameBuilder::Build(EditorContext& context, const std::filesystem::path& output)
    {
        Runtime::Project& project = context.GetProjectService().GetProject();
        if (!project.GetStartupLevel().IsValid())
        {
            return EditorError(EditorText::NoStartupLevel);
        }
        LevelService& levels = context.GetLevelService();
        bool saved = !levels.IsDirty() || levels.SaveLevel();
        if (!saved || (levels.HasUnsavedChanges() && !levels.SaveUnsavedChanges()))
        {
            return EditorError(EditorText::SavingLevelFailed);
        }
        if (!Runtime::EngineStamp::IsCurrent(Core::FileSystem::ExecutableDirectory()))
        {
            return EditorError(EditorText::BuildWithChangedEngine);
        }
        std::filesystem::path module = project.GetGameModulePath();
        bool hasGameCode = Runtime::GameSources::HasSources(project);
        if (hasGameCode && std::filesystem::exists(module) && !Runtime::EngineStamp::IsCurrent(project.GetBinariesDirectory()))
        {
            return EditorError(EditorText::BuildNeedsCompile);
        }
        if (hasGameCode && !std::filesystem::exists(module))
        {
            return EditorError(EditorText::BuildWithoutGameCode);
        }
        if (hasGameCode && !Runtime::GameSources::IsModuleCurrent(project))
        {
            return EditorError(EditorText::BuildWithUncompiledChanges);
        }
        if (!std::filesystem::exists(Core::FileSystem::ExecutableDirectory() / Runtime::BuildLayout::PlayerExecutableFileName()))
        {
            return EditorError(EditorText::PlayerNotFound);
        }
        Core::Log::Info(Text(EditorText::BuildingGame, project.GetName(), output.generic_string()));
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        database.Refresh();
        std::vector<Core::Error> cookFailures = database.CookAll();
        if (!cookFailures.empty())
        {
            std::string cookErrors;
            for (const Core::Error& failure : cookFailures)
            {
                cookErrors += failure.GetText() + "\n";
            }
            return EditorError(EditorText::CookFailed, cookErrors);
        }

        std::filesystem::path staging = WithSuffix(output, StagingSuffix);
        std::error_code code;
        std::filesystem::remove_all(staging, code);
        Core::Result<void, EditorError> built = StageGame(project, staging);
        if (built)
        {
            built = WriteBuiltFiles(staging);
        }
        if (built)
        {
            built = KeepAddedFiles(output, staging);
        }
        if (built)
        {
            built = ReplaceOutput(staging, output);
        }
        if (!built)
        {
            std::filesystem::remove_all(staging, code);
            return built;
        }
        std::filesystem::path executable = output / Runtime::BuildLayout::PlayerExecutableFileName(project.GetGameModuleName());
        Core::Log::Info(Text(EditorText::BuildFinished, executable.generic_string()));
        return {};
    }
}
