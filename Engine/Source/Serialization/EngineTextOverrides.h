#pragma once

#include "Core/Result.h"

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Serialization
{
    Core::Result<std::vector<std::string>> LoadEngineTextOverrides(const std::filesystem::path& path);
}
