#include "CompileCache.h"

#include "Core/EngineInfo.h"
#include "Core/FileSystem.h"
#include "Core/StringUtils.h"
#include "EditorLayout.h"

#include <map>
#include <optional>
#include <string>

namespace DeimosForge::Editor::CompileCache
{
    namespace
    {
        constexpr const char* CacheFileName = "CMakeCache.txt";
        constexpr const char* ProjectEntry = "CMAKE_HOME_DIRECTORY";
        constexpr const char* CMakeEntry = "CMAKE_COMMAND";
        constexpr const char* GeneratorEntry = "CMAKE_GENERATOR";
        constexpr const char* NinjaEntry = "CMAKE_MAKE_PROGRAM";
        constexpr const char* CompilerEntry = "CMAKE_CXX_COMPILER";

        std::map<std::string, std::string> ReadEntries(const std::string& text)
        {
            std::map<std::string, std::string> entries;
            for (const std::string& line : Core::Split(text, '\n'))
            {
                size_t type = line.find(':');
                size_t value = line.find('=');
                if (type != std::string::npos && value != std::string::npos && type < value)
                {
                    entries[line.substr(0, type)] = Core::Trim(line.substr(value + 1));
                }
            }
            return entries;
        }

        bool IsSameVersion(const std::filesystem::path& buildDirectory)
        {
            std::optional<std::string> version = Core::FileSystem::ReadText(buildDirectory / VersionFileName);
            return version && *version == Core::EngineVersion;
        }

        bool IsSameFile(const std::string& cached, const std::filesystem::path& expected)
        {
            std::error_code error;
            return std::filesystem::equivalent(cached, expected, error);
        }
    }

    bool IsCurrent(const std::filesystem::path& buildDirectory, const Inputs& inputs)
    {
        std::optional<std::string> cache = Core::FileSystem::ReadText(buildDirectory / CacheFileName);
        if (!cache || !IsSameVersion(buildDirectory))
        {
            return false;
        }
        std::map<std::string, std::string> entries = ReadEntries(*cache);
        if (!IsSameFile(entries[ProjectEntry], inputs.project) || !IsSameFile(entries[EditorLayout::SdkVariable], inputs.sdk) || !IsSameFile(entries[CMakeEntry], inputs.toolchain.cmake))
        {
            return false;
        }
        if (!inputs.toolchain.ninja.empty() && (entries[GeneratorEntry] != EditorLayout::NinjaGenerator || !IsSameFile(entries[NinjaEntry], inputs.toolchain.ninja)))
        {
            return false;
        }
        std::error_code error;
        return inputs.toolchain.compiler.empty() ? std::filesystem::exists(entries[CompilerEntry], error) : IsSameFile(entries[CompilerEntry], inputs.toolchain.compiler);
    }

    bool WriteVersion(const std::filesystem::path& buildDirectory)
    {
        return Core::FileSystem::WriteText(buildDirectory / VersionFileName, Core::EngineVersion);
    }
}
