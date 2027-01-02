#pragma once

#include "Core/Result.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    class ProjectPackages;
}

namespace DeimosForge::Runtime::EnginePackages
{
    struct Module
    {
        std::string package;
        std::string feature;
        std::string library;
        std::filesystem::path source;
    };

    std::filesystem::path GetDirectory();
    const std::vector<Module>& GetModules();
    std::vector<Module> GetAddedModules(const ProjectPackages& packages);
    std::map<std::string, std::string> GetMissingModules(const ProjectPackages& packages);
    bool IsEngineModule(const std::string& library);
    bool IsEnginePackage(const std::string& name);
    std::filesystem::path GetSourceDirectory(const std::string& library);
    Core::Result<void> LoadLibraries(const std::vector<std::string>& names);
    ProjectPackages AllPackages();
}
