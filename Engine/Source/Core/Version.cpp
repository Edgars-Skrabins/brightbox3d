#include "Core/Version.h"

#include "Core/EngineInfo.h"
#include "Core/StringUtils.h"

#include <charconv>
#include <format>
#include <vector>

namespace BrightBox3D::Core
{
    namespace
    {
        constexpr std::string_view SuffixCharacters = "-+";
        constexpr size_t VersionPartCount = 3;
    }

    std::string Version::ToString() const
    {
        return std::format("{}.{}.{}", major, minor, patch);
    }

    std::optional<Version> Version::Parse(std::string_view text)
    {
        std::vector<std::string> parts = Split(text.substr(0, text.find_first_of(SuffixCharacters)), '.');
        if (parts.size() != VersionPartCount)
        {
            return std::nullopt;
        }
        int numbers[VersionPartCount] = {};
        for (size_t index = 0; index < VersionPartCount; ++index)
        {
            const char* end = parts[index].data() + parts[index].size();
            auto [parsed, error] = std::from_chars(parts[index].data(), end, numbers[index]);
            if (error != std::errc() || parsed != end || numbers[index] < 0)
            {
                return std::nullopt;
            }
        }
        return Version{ numbers[0], numbers[1], numbers[2] };
    }

    Version Version::Engine()
    {
        return Parse(EngineVersion).value_or(Version());
    }
}
