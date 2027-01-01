#pragma once

#include <filesystem>

namespace BrightBox3D::Runtime::EngineStamp
{
    inline constexpr const char* FileName = "EngineFingerprint.txt";

    bool IsCurrent(const std::filesystem::path& directory);
    bool Write(const std::filesystem::path& directory);
}
