#include "UI/CssValues.h"

#include "Core/StringUtils.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace DeimosForge::UI
{
    namespace
    {
        constexpr std::string_view AutoKeyword = "auto";
        constexpr std::string_view PercentSuffix = "%";
        constexpr std::string_view PixelSuffix = "px";
        constexpr std::string_view RgbPrefix = "rgb";
        constexpr char HexPrefix = '#';
        constexpr float ChannelMax = 255.0f;
        constexpr int HexBase = 16;
        constexpr size_t MinRgbParts = 3;
        constexpr size_t MaxRgbParts = 4;

        struct NamedColor
        {
            std::string_view name;
            Math::Color color;
        };

        constexpr NamedColor NamedColors[] = {
            { "white", { 1, 1, 1, 1 } },
            { "black", { 0, 0, 0, 1 } },
            { "red", { 1, 0, 0, 1 } },
            { "green", { 0, 0.5f, 0, 1 } },
            { "lime", { 0, 1, 0, 1 } },
            { "blue", { 0, 0, 1, 1 } },
            { "yellow", { 1, 1, 0, 1 } },
            { "orange", { 1, 0.65f, 0, 1 } },
            { "gray", { 0.5f, 0.5f, 0.5f, 1 } },
            { "grey", { 0.5f, 0.5f, 0.5f, 1 } },
            { "transparent", { 0, 0, 0, 0 } },
        };

        std::optional<int> HexDigit(char c)
        {
            if (c >= '0' && c <= '9')
            {
                return c - '0';
            }
            if (c >= 'a' && c <= 'f')
            {
                return c - 'a' + 10;
            }
            return std::nullopt;
        }

        bool ParseHexColor(std::string_view digits, Math::Color& color)
        {
            float components[4] = { 1, 1, 1, 1 };
            bool shortForm = digits.size() == 3 || digits.size() == 4;
            bool longForm = digits.size() == 6 || digits.size() == 8;
            if (!shortForm && !longForm)
            {
                return false;
            }
            size_t count = shortForm ? digits.size() : digits.size() / 2;
            for (size_t i = 0; i < count; ++i)
            {
                std::optional<int> high = HexDigit(shortForm ? digits[i] : digits[i * 2]);
                std::optional<int> low = shortForm ? high : HexDigit(digits[i * 2 + 1]);
                if (!high || !low)
                {
                    return false;
                }
                components[i] = static_cast<float>(*high * HexBase + *low) / ChannelMax;
            }
            color = { components[0], components[1], components[2], components[3] };
            return true;
        }

        bool ParseRgbColor(const std::string& text, Math::Color& color)
        {
            size_t open = text.find('(');
            size_t close = text.find(')');
            if (open == std::string::npos || close == std::string::npos)
            {
                return false;
            }
            std::vector<std::string> parts = Core::Split(std::string_view(text).substr(open + 1, close - open - 1), ',');
            if (parts.size() < MinRgbParts || parts.size() > MaxRgbParts)
            {
                return false;
            }
            float channels[MaxRgbParts] = { 0.0f, 0.0f, 0.0f, 1.0f };
            for (size_t i = 0; i < parts.size(); ++i)
            {
                std::optional<float> value = ParseNumber(parts[i]);
                if (!value)
                {
                    return false;
                }
                channels[i] = *value;
            }
            color = { channels[0] / ChannelMax, channels[1] / ChannelMax, channels[2] / ChannelMax, channels[3] };
            return true;
        }
    }

    std::vector<std::string> SplitWords(std::string_view text)
    {
        std::vector<std::string> words(1);
        int depth = 0;
        for (char c : text)
        {
            if (depth == 0 && std::isspace(static_cast<unsigned char>(c)))
            {
                words.emplace_back();
                continue;
            }
            depth += c == '(' ? 1 : (c == ')' ? -1 : 0);
            words.back() += c;
        }
        std::erase_if(words, [](const std::string& word) { return word.empty(); });
        return words;
    }

    std::optional<float> ParseNumber(std::string_view input)
    {
        std::string text = Core::Trim(input);
        char* end = nullptr;
        float value = std::strtof(text.c_str(), &end);
        if (text.empty() || *end != '\0' || !std::isfinite(value))
        {
            return std::nullopt;
        }
        return value;
    }

    std::optional<Length> ParseLength(std::string_view input)
    {
        std::string text = Core::ToLower(Core::Trim(input));
        if (text == AutoKeyword)
        {
            return Length::Auto();
        }
        if (Core::EndsWith(text, PercentSuffix))
        {
            std::optional<float> percent = ParseNumber(std::string_view(text).substr(0, text.size() - PercentSuffix.size()));
            return percent ? std::optional(Length::Percent(*percent)) : std::nullopt;
        }
        if (Core::EndsWith(text, PixelSuffix))
        {
            text.resize(text.size() - PixelSuffix.size());
        }
        std::optional<float> pixels = ParseNumber(text);
        return pixels ? std::optional(Length::Pixels(*pixels)) : std::nullopt;
    }

    bool ParseColor(std::string_view input, Math::Color& color)
    {
        std::string text = Core::ToLower(Core::Trim(input));
        if (!text.empty() && text[0] == HexPrefix)
        {
            return ParseHexColor(std::string_view(text).substr(1), color);
        }
        if (Core::StartsWith(text, RgbPrefix))
        {
            return ParseRgbColor(text, color);
        }
        for (const NamedColor& named : NamedColors)
        {
            if (named.name == text)
            {
                color = named.color;
                return true;
            }
        }
        return false;
    }

    std::optional<std::array<Length, BoxSideCount>> ParseBox(std::string_view text)
    {
        std::vector<Length> sides;
        for (const std::string& word : SplitWords(text))
        {
            std::optional<Length> side = ParseLength(word);
            if (!side)
            {
                return std::nullopt;
            }
            sides.push_back(*side);
        }
        if (sides.empty() || sides.size() > BoxSideCount)
        {
            return std::nullopt;
        }
        Length top = sides[0];
        Length right = sides.size() > 1 ? sides[1] : top;
        Length bottom = sides.size() > 2 ? sides[2] : top;
        Length left = sides.size() > 3 ? sides[3] : right;
        return std::array<Length, BoxSideCount>{ top, right, bottom, left };
    }

    std::string ParseFontFamily(std::string_view text)
    {
        std::string family = Core::Trim(text);
        if (family.size() >= 2 && (family.front() == '"' || family.front() == '\''))
        {
            family = family.substr(1, family.size() - 2);
        }
        return family;
    }
}
