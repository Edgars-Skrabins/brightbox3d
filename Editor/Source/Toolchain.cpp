#include "Toolchain.h"

#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Core/StringUtils.h"
#include "EditorContent.h"
#include "EditorLayout.h"

#include <cstdlib>
#include <string_view>

namespace DeimosForge::Editor
{
    namespace
    {
        bool IsFile(const std::filesystem::path& path)
        {
            std::error_code error;
            return std::filesystem::is_regular_file(path, error);
        }

        std::string EnvironmentValue(const char* name)
        {
            const char* value = std::getenv(name);
            return value ? value : "";
        }

        std::filesystem::path FindOnPath(const std::string& searchPath, const char* executable)
        {
            for (const std::string& entry : Core::Split(searchPath, EditorLayout::PathListSeparator))
            {
                if (!entry.empty() && IsFile(std::filesystem::path(entry) / executable))
                {
                    return std::filesystem::path(entry) / executable;
                }
            }
            return {};
        }

        std::filesystem::path FindNinja()
        {
            std::filesystem::path ninja = Core::FileSystem::ExecutableDirectory() / EditorLayout::NinjaExecutable;
            return IsFile(ninja) ? ninja : std::filesystem::path();
        }

#if defined(_WIN32)
        constexpr const char* ProgramFilesVariable = "ProgramFiles(x86)";
        constexpr const char* TargetArchitectureVariable = "VSCMD_ARG_TGT_ARCH";
        constexpr const char* TargetArchitecture = "x64";
        constexpr const char* CompilerExecutable = "cl.exe";
        constexpr const char* InstallationFinder = "Microsoft Visual Studio/Installer/vswhere.exe";
        constexpr const char* CompilerComponent = "Microsoft.VisualStudio.Component.VC.Tools.x86.x64";
        constexpr const char* EnvironmentSetup = "VC/Auxiliary/Build/vcvars64.bat";
        constexpr const char* InstalledCMake = "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe";
        constexpr const char* EnvironmentReader = "Toolchain/CompilerEnvironment.bat";

        std::filesystem::path FindVisualStudio()
        {
            std::filesystem::path finder = std::filesystem::path(EnvironmentValue(ProgramFilesVariable)) / InstallationFinder;
            if (!IsFile(finder))
            {
                return {};
            }
            Core::ProcessResult result = Core::Process::Run({ finder.string(), "-latest", "-products", "*", "-requires", CompilerComponent, "-property", "installationPath", "-utf8" });
            return result.exitCode == 0 ? std::filesystem::path(Core::Trim(result.output)) : std::filesystem::path();
        }

        std::vector<std::string> ReadCompilerEnvironment(const std::filesystem::path& installation)
        {
            std::filesystem::path reader = (EditorContentDirectory() / EnvironmentReader).make_preferred();
            std::filesystem::path setup = (installation / EnvironmentSetup).make_preferred();
            Core::ProcessResult result = Core::Process::Run({ reader.string(), setup.string() }, {}, nullptr, Core::ProcessConsole::Utf8);
            std::vector<std::string> environment;
            if (result.exitCode != 0)
            {
                return environment;
            }
            for (const std::string& line : Core::Split(result.output, '\n'))
            {
                std::string variable = Core::EndsWith(line, "\r") ? line.substr(0, line.size() - 1) : line;
                if (variable.find('=') != std::string::npos)
                {
                    environment.push_back(variable);
                }
            }
            return environment;
        }

        std::string SearchPath(const std::vector<std::string>& environment)
        {
            std::string prefix = Core::ToLower(EditorLayout::PathVariable) + "=";
            for (const std::string& variable : environment)
            {
                if (Core::StartsWith(Core::ToLower(variable), prefix))
                {
                    return variable.substr(prefix.size());
                }
            }
            return {};
        }

        bool FindCompiler(Toolchain& toolchain)
        {
            if (EnvironmentValue(TargetArchitectureVariable) == TargetArchitecture)
            {
                toolchain.compiler = FindOnPath(EnvironmentValue(EditorLayout::PathVariable), CompilerExecutable);
                if (!toolchain.compiler.empty())
                {
                    return true;
                }
            }
            std::filesystem::path installation = FindVisualStudio();
            if (installation.empty())
            {
                return false;
            }
            toolchain.environment = ReadCompilerEnvironment(installation);
            toolchain.compiler = FindOnPath(SearchPath(toolchain.environment), CompilerExecutable);
            return !toolchain.compiler.empty();
        }

        std::filesystem::path FindInstalledCMake()
        {
            std::filesystem::path installation = FindVisualStudio();
            return !installation.empty() && IsFile(installation / InstalledCMake) ? installation / InstalledCMake : std::filesystem::path();
        }
#elif defined(__APPLE__)
        bool FindCompiler(Toolchain&)
        {
            return Core::Process::Run({ "/usr/bin/xcrun", "--find", "c++" }).exitCode == 0;
        }

        std::filesystem::path FindInstalledCMake()
        {
            return {};
        }
#else
        constexpr const char* CompilerExecutables[] = { "c++", "g++", "clang++" };

        bool FindCompiler(Toolchain& toolchain)
        {
            for (const char* executable : CompilerExecutables)
            {
                toolchain.compiler = FindOnPath(EnvironmentValue(EditorLayout::PathVariable), executable);
                if (!toolchain.compiler.empty())
                {
                    return true;
                }
            }
            return false;
        }

        std::filesystem::path FindInstalledCMake()
        {
            return {};
        }
#endif
    }

    std::filesystem::path Toolchain::FindCMake()
    {
        std::filesystem::path shipped = Core::FileSystem::ExecutableDirectory() / EditorLayout::ShippedCMakeFolder / EditorLayout::CMakeExecutable;
        if (IsFile(shipped))
        {
            return shipped;
        }
        std::filesystem::path onPath = FindOnPath(EnvironmentValue(EditorLayout::PathVariable), EditorLayout::CMakeExecutable);
        if (!onPath.empty())
        {
            return onPath;
        }
        for (const char* location : EditorLayout::CMakeInstallLocations)
        {
            if (IsFile(location))
            {
                return location;
            }
        }
        return FindInstalledCMake();
    }

    Core::Result<Toolchain, EditorError> Toolchain::Find()
    {
        Toolchain toolchain;
        toolchain.cmake = FindCMake();
        if (toolchain.cmake.empty())
        {
            return EditorError(EditorText::CMakeNotFoundError);
        }
        toolchain.ninja = FindNinja();
        if (!FindCompiler(toolchain))
        {
            return EditorError(EditorText::CompilerNotFoundError, EditorLayout::CompilerProductName, EditorLayout::CompilerDownloadUrl);
        }
        return toolchain;
    }
}
