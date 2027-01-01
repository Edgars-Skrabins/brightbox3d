#pragma once

#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace DeimosForge::Core
{
    struct Version
    {
        int major = 0;
        int minor = 0;
        int patch = 0;

        auto operator<=>(const Version&) const = default;

        bool IsCompatibleWith(const Version& other) const { return major == other.major && minor == other.minor; }
        std::string ToString() const;

        static std::optional<Version> Parse(std::string_view text);
        static Version Engine();
    };
}
