#include "Runtime/ProjectTemplates.h"

#include "Core/FileSystem.h"
#include "Core/TemplateFile.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/Project.h"

namespace DeimosForge::Runtime::ProjectTemplates
{
    namespace
    {
        constexpr const char* TemplatesFolder = "Templates";
        constexpr const char* GameCMakeListsTemplate = "GameCMakeLists.txt.in";
        constexpr const char* GitIgnoreTemplate = "ProjectGitignore.in";

        std::filesystem::path TemplatePath(const char* name)
        {
            return Core::FileSystem::EngineContentDirectory() / TemplatesFolder / name;
        }
    }

    std::optional<std::string> GameCMakeLists(const Project& project, const std::filesystem::path& sdk)
    {
        std::string packages;
        for (const EnginePackages::Module& module : EnginePackages::GetAddedModules(project.GetPackages()))
        {
            packages += " " + module.library;
        }
        std::string sources;
        for (const std::filesystem::path& source : project.GetSourceDirectories())
        {
            sources += " \"" + Core::FileSystem::ToGenericString(source) + "\"";
        }
        const Core::TemplateValue values[] = {
            { "NAME", project.GetGameModuleName() },
            { "SDK", Core::FileSystem::ToGenericString(sdk) },
            { "PACKAGES", packages },
            { "SOURCES", sources },
            { "STAGING", (std::filesystem::path(ProjectLayout::BinariesFolder) / ProjectLayout::StagingFolder).generic_string() },
        };
        return Core::RenderTemplate(TemplatePath(GameCMakeListsTemplate), values);
    }

    std::optional<std::string> GitIgnore()
    {
        const Core::TemplateValue values[] = {
            { "CACHE", ProjectLayout::CacheFolder },
            { "BUILD", ProjectLayout::BuildFolder },
            { "BINARIES", ProjectLayout::BinariesFolder },
            { "CMAKE_LISTS", ProjectLayout::CMakeListsFileName },
        };
        return Core::RenderTemplate(TemplatePath(GitIgnoreTemplate), values);
    }
}
