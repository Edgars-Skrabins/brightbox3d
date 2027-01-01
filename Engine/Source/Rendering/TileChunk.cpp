#include "Rendering/TileChunk.h"

#include <algorithm>
#include <charconv>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr char PositionSeparator = ',';
        constexpr char HeaderSeparator = ':';
        constexpr char RunSeparator = ' ';
        constexpr char CountSeparator = '*';

        int32_t FloorDivide(int32_t value)
        {
            return value >= 0 ? value / TileChunkSize : -((-(value + 1)) / TileChunkSize) - 1;
        }

        class TextReader
        {
        public:
            explicit TextReader(const std::string& text) : m_position(text.data()), m_end(text.data() + text.size()) {}

            bool ReadNumber(int32_t& value)
            {
                auto [next, error] = std::from_chars(m_position, m_end, value);
                m_position = next;
                return error == std::errc();
            }

            bool Skip(char expected)
            {
                if (m_position == m_end || *m_position != expected)
                {
                    return false;
                }
                ++m_position;
                return true;
            }

            bool IsAtEnd() const { return m_position == m_end; }

        private:
            const char* m_position;
            const char* m_end;
        };
    }

    TileChunk::TileChunk()
    {
        tiles.fill(EmptyTile);
    }

    TilePosition TileChunk::PositionOf(const TilePosition& tile)
    {
        return { FloorDivide(tile.x), FloorDivide(tile.y) };
    }

    size_t TileChunk::IndexOf(const TilePosition& tile)
    {
        constexpr uint32_t mask = TileChunkSize - 1;
        return static_cast<size_t>(static_cast<uint32_t>(tile.y) & mask) * TileChunkSize + (static_cast<uint32_t>(tile.x) & mask);
    }

    bool TileChunk::IsEmpty() const
    {
        return std::ranges::all_of(tiles, [](int32_t tile) { return tile == EmptyTile; });
    }

    std::string TileChunk::Encode(const TilePosition& position) const
    {
        std::string text = std::to_string(position.x) + PositionSeparator + std::to_string(position.y) + HeaderSeparator;
        for (size_t start = 0; start < tiles.size();)
        {
            size_t end = start + 1;
            while (end < tiles.size() && tiles[end] == tiles[start])
            {
                ++end;
            }
            if (start > 0)
            {
                text += RunSeparator;
            }
            text += std::to_string(tiles[start]);
            if (end - start > 1)
            {
                text += CountSeparator + std::to_string(end - start);
            }
            start = end;
        }
        return text;
    }

    std::optional<TilePosition> TileChunk::Decode(const std::string& text, TileChunk& chunk)
    {
        TextReader reader(text);
        TilePosition position;
        if (!reader.ReadNumber(position.x) || !reader.Skip(PositionSeparator) || !reader.ReadNumber(position.y) || !reader.Skip(HeaderSeparator))
        {
            return std::nullopt;
        }
        size_t index = 0;
        do
        {
            int32_t tile = EmptyTile;
            int32_t count = 1;
            if (!reader.ReadNumber(tile) || tile < EmptyTile || (reader.Skip(CountSeparator) && !reader.ReadNumber(count)))
            {
                return std::nullopt;
            }
            if (count < 1 || static_cast<size_t>(count) > chunk.tiles.size() - index)
            {
                return std::nullopt;
            }
            std::fill_n(chunk.tiles.begin() + static_cast<std::ptrdiff_t>(index), count, tile);
            index += static_cast<size_t>(count);
        } while (reader.Skip(RunSeparator));
        return reader.IsAtEnd() && index == chunk.tiles.size() ? std::optional(position) : std::nullopt;
    }
}
