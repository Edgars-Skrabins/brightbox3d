#pragma once

#include "Core/Profiler.h"

namespace DeimosForge::Level::ProfileMarkers
{
    inline constexpr Core::ProfileMarker Update{ "Level.Update" };
    inline constexpr Core::ProfileMarker Starts{ "Starts" };
    inline constexpr Core::ProfileMarker Timers{ "Timers" };
    inline constexpr Core::ProfileMarker FixedSteps{ "Fixed Steps" };
    inline constexpr Core::ProfileMarker Updates{ "Updates" };
    inline constexpr Core::ProfileMarker LateUpdates{ "Late Updates" };
    inline constexpr Core::ProfileMarker Destroy{ "Destroy" };
    inline constexpr Core::ProfileMarker StreamCollection{ "Stream Collection" };
}
