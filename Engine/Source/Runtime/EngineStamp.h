#pragma once

#include <filesystem>

namespace DeimosForge::Runtime::EngineStamp
{
    inline constexpr const char* FileName = "EngineFingerprint.txt";

    bool IsCurrent(const std::filesystem::path& directory);
    bool Write(const std::filesystem::path& directory);
}
