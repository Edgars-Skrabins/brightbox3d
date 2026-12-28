#pragma once

#include "Toolchain.h"

#include <filesystem>

namespace BrightBox3D::Editor::CompileCache
{
    struct Inputs
    {
        std::filesystem::path project;
        std::filesystem::path sdk;
        const Toolchain& toolchain;
    };

    bool IsCurrent(const std::filesystem::path& buildDirectory, const Inputs& inputs);
}
