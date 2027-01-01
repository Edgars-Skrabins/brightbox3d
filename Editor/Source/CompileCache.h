#pragma once

#include "Toolchain.h"

#include <filesystem>

namespace DeimosForge::Editor::CompileCache
{
    inline constexpr const char* VersionFileName = "EngineVersion.txt";

    struct Inputs
    {
        std::filesystem::path project;
        std::filesystem::path sdk;
        const Toolchain& toolchain;
    };

    bool IsCurrent(const std::filesystem::path& buildDirectory, const Inputs& inputs);
    bool WriteVersion(const std::filesystem::path& buildDirectory);
}
