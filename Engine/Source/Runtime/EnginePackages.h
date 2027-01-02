#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Runtime::EnginePackages
{
    struct Module
    {
        std::string package;
        std::string library;
        std::filesystem::path source;
    };

    const std::vector<Module>& GetModules();
    bool IsEngineModule(const std::string& library);
    std::filesystem::path GetSourceDirectory(const std::string& library);
}
