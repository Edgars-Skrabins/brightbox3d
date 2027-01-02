#pragma once

namespace DeimosForge::Framework::SaveFileSchema
{
    inline constexpr int CurrentVersion = 1;

    inline constexpr char Extension[] = ".save";
    inline constexpr char Version[] = "version";
    inline constexpr char SavedAt[] = "savedAt";
    inline constexpr char Data[] = "data";
    inline constexpr char Properties[] = "properties";
}
