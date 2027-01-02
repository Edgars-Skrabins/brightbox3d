#include "Runtime/GameSources.h"

#include "Core/StringUtils.h"
#include "Runtime/PackageSchema.h"
#include "Runtime/Project.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace DeimosForge::Runtime::GameSources
{
    namespace
    {
        constexpr std::array<std::string_view, 2> CompiledExtensions = { ".cpp", ".h" };
        constexpr std::array<std::string_view, 4> SourceExtensions = { ".cpp", ".h", ".hpp", ".inl" };

        bool HasCompiledFile(const std::filesystem::path& directory)
        {
            std::error_code error;
            for (std::filesystem::recursive_directory_iterator it(directory, error), end; !error && it != end; it.increment(error))
            {
                if (std::ranges::find(CompiledExtensions, it->path().extension().string()) != CompiledExtensions.end())
                {
                    return true;
                }
            }
            return false;
        }

        bool HasFileNewerThan(const std::filesystem::path& directory, std::filesystem::file_time_type time)
        {
            std::error_code error;
            if (std::filesystem::last_write_time(directory, error) > time)
            {
                return true;
            }
            for (std::filesystem::recursive_directory_iterator it(directory, error), end; !error && it != end; it.increment(error))
            {
                if ((it->is_directory(error) || IsSource(it->path())) && it->last_write_time(error) > time)
                {
                    return true;
                }
            }
            return false;
        }
    }

    bool IsSource(const std::filesystem::path& path)
    {
        return std::ranges::find(SourceExtensions, Core::ToLower(path.extension().string())) != SourceExtensions.end();
    }

    std::vector<std::filesystem::path> FindSources(const std::filesystem::path& directory)
    {
        std::vector<std::filesystem::path> sources;
        std::error_code error;
        for (std::filesystem::recursive_directory_iterator it(directory, error), end; !error && it != end; it.increment(error))
        {
            if (it->is_regular_file() && IsSource(it->path()))
            {
                sources.push_back(it->path());
            }
        }
        return sources;
    }

    bool HasSources(const Project& project)
    {
        return std::ranges::any_of(project.GetSourceDirectories(), HasCompiledFile);
    }

    bool IsModuleCurrent(const Project& project)
    {
        std::error_code error;
        std::filesystem::file_time_type compiled = std::filesystem::last_write_time(project.GetGameModulePath(), error);
        if (error || std::filesystem::last_write_time(project.GetRoot() / PackageSchema::ProjectFileName, error) > compiled)
        {
            return false;
        }
        return std::ranges::none_of(project.GetSourceDirectories(), [&](const std::filesystem::path& directory) { return HasFileNewerThan(directory, compiled); });
    }
}
