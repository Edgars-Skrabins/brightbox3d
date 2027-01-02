#pragma once

#include "Core/Profiler.h"

namespace DeimosForge::Physics::ProfileMarkers
{
    inline constexpr Core::ProfileMarker Sync{ "Physics.Sync" };
    inline constexpr Core::ProfileMarker Step{ "Physics.Step" };
}
