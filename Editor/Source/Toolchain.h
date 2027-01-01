#pragma once

#include "EditorText.h"

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Editor
{
    struct Toolchain
    {
        std::filesystem::path cmake;
        std::filesystem::path ninja;
        std::filesystem::path compiler;
        std::vector<std::string> environment;

        static Core::Result<Toolchain, EditorError> Find();
        static std::filesystem::path FindCMake();
    };
}
