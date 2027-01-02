#pragma once

#include "Core/Result.h"
#include "Level/Level.h"
#include "Runtime/GameManifest.h"

#include <memory>
#include <string>

namespace DeimosForge::Player::GameLevel
{
    Core::Result<std::unique_ptr<Level::Level>> Load(const Runtime::GameManifest& manifest, const std::string& path);
}
