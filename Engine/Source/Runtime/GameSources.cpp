#include "Runtime/GameSources.h"

#include "Core/StringUtils.h"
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
    }

    bool IsSource(const std::filesystem::path& path)
    {
        return std::ranges::find(SourceExtensions, Core::ToLower(path.extension().string())) != SourceExtensions.end();
    }

    bool HasSources(const Project& project)
    {
        std::error_code error;
        for (std::filesystem::recursive_directory_iterator it(project.GetScriptsDirectory(), error), end; !error && it != end; it.increment(error))
        {
            if (std::ranges::find(CompiledExtensions, it->path().extension().string()) != CompiledExtensions.end())
            {
                return true;
            }
        }
        return false;
    }

    bool IsModuleCurrent(const Project& project)
    {
        std::error_code error;
        std::filesystem::file_time_type compiled = std::filesystem::last_write_time(project.GetGameModulePath(), error);
        std::filesystem::path scripts = project.GetScriptsDirectory();
        if (error || std::filesystem::last_write_time(scripts, error) > compiled)
        {
            return false;
        }
        for (std::filesystem::recursive_directory_iterator it(scripts, error), end; !error && it != end; it.increment(error))
        {
            if ((it->is_directory(error) || IsSource(it->path())) && it->last_write_time(error) > compiled)
            {
                return false;
            }
        }
        return true;
    }
}
