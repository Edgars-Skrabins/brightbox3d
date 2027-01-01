#include "Runtime/EngineStamp.h"

#include "Core/EngineFingerprint.h"
#include "Core/FileSystem.h"

#include <optional>
#include <string>

namespace BrightBox3D::Runtime::EngineStamp
{
    bool IsCurrent(const std::filesystem::path& directory)
    {
        std::optional<std::string> fingerprint = Core::FileSystem::ReadText(directory / FileName);
        return fingerprint && *fingerprint == Core::EngineFingerprint();
    }

    bool Write(const std::filesystem::path& directory)
    {
        return Core::FileSystem::WriteText(directory / FileName, Core::EngineFingerprint());
    }
}
