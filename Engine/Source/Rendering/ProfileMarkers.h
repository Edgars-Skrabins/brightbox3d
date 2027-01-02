#pragma once

#include "Core/Profiler.h"

namespace DeimosForge::Rendering::ProfileMarkers
{
    inline constexpr Core::ProfileMarker Render{ "Renderer.Render" };
    inline constexpr Core::ProfileMarker Collect{ "Renderer.Collect" };
    inline constexpr Core::ProfileMarker Shadows{ "Shadows" };
    inline constexpr Core::ProfileMarker LocalShadows{ "Local Shadows" };
    inline constexpr Core::ProfileMarker GBuffer{ "G-Buffer" };
    inline constexpr Core::ProfileMarker SSAO{ "SSAO" };
    inline constexpr Core::ProfileMarker Lighting{ "Lighting" };
    inline constexpr Core::ProfileMarker Transparent{ "Transparent" };
    inline constexpr Core::ProfileMarker PostProcess{ "Post Process" };
    inline constexpr Core::ProfileMarker AntiAliasing{ "Anti-Aliasing" };
    inline constexpr Core::ProfileMarker Lines{ "Lines" };
}
