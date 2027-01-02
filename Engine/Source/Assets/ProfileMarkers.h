#pragma once

#include "Core/Profiler.h"

namespace DeimosForge::Assets::ProfileMarkers
{
    inline constexpr Core::ProfileMarker LoadAsset{ "Load Asset" };
    inline constexpr Core::ProfileMarker CookAsset{ "Cook Asset" };
}
