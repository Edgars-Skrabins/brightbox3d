#include "Runtime/EngineStamp.h"

#include "Core/EngineInfo.h"
#include "Core/FileSystem.h"

#include <optional>
#include <string>

namespace BrightBox3D::Runtime::EngineStamp
{
    bool IsCurrent(const std::filesystem::path& directory)
    {
        std::optional<std::string> version = Core::FileSystem::ReadText(directory / FileName);
        return version && *version == Core::EngineVersion;
    }

    bool Write(const std::filesystem::path& directory)
    {
        return Core::FileSystem::WriteText(directory / FileName, Core::EngineVersion);
    }
}
