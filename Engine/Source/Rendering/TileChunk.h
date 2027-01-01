#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <string>

namespace DeimosForge::Rendering
{
    constexpr int32_t EmptyTile = -1;
    constexpr int32_t TileChunkSize = 32;

    struct TilePosition
    {
        int32_t x = 0;
        int32_t y = 0;

        auto operator<=>(const TilePosition& other) const = default;
    };

    struct TileChunk
    {
        TileChunk();

        static TilePosition PositionOf(const TilePosition& tile);
        static size_t IndexOf(const TilePosition& tile);

        bool IsEmpty() const;
        std::string Encode(const TilePosition& position) const;
        static std::optional<TilePosition> Decode(const std::string& text, TileChunk& chunk);

        std::array<int32_t, TileChunkSize * TileChunkSize> tiles;
        uint64_t revision = 0;
        std::string encoded;
    };
}
