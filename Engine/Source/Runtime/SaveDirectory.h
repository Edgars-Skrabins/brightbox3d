#pragma once

#include <filesystem>

namespace DeimosForge::Runtime::SaveDirectory
{
    std::filesystem::path ForProject(const std::filesystem::path& root);
    std::filesystem::path ForPackagedGame();
    std::filesystem::path ResetForAutomatedRun(const std::filesystem::path& root);
}
