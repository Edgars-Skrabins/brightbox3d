#include "Rendering/SpriteSheet.h"

#include "Core/Hash.h"

#include <algorithm>
#include <cmath>

namespace DeimosForge::Rendering
{
    namespace
    {
        int32_t CellCount(float textureSize, float margin, float cell, float spacing)
        {
            if (cell < 1.0f || cell + spacing < 1.0f)
            {
                return 0;
            }
            return std::max(0, static_cast<int32_t>(std::floor((textureSize - margin + spacing) / (cell + spacing))));
        }

        bool IsInside(const SpriteFrame& frame, const Math::Vector2& textureSize)
        {
            return frame.size.x > 0.0f && frame.size.y > 0.0f && frame.position.x >= 0.0f && frame.position.y >= 0.0f && frame.position.x + frame.size.x <= textureSize.x && frame.position.y + frame.size.y <= textureSize.y;
        }
    }

    bool SpriteSheet::IsPropertyVisible(const Reflection::PropertyInfo& property) const
    {
        const void* value = property.GetValuePointer(this);
        if (value == &m_cellSize || value == &m_margin || value == &m_spacing)
        {
            return m_slicing == SpriteSlicing::Grid;
        }
        if (value == &m_rectangles)
        {
            return m_slicing == SpriteSlicing::Custom;
        }
        if (value == &m_frameNames)
        {
            return m_slicing != SpriteSlicing::Single;
        }
        return true;
    }

    int32_t SpriteSheet::GetColumns(const Math::Vector2& textureSize) const
    {
        return m_slicing == SpriteSlicing::Grid ? CellCount(textureSize.x, m_margin.x, m_cellSize.x, m_spacing.x) : 1;
    }

    int32_t SpriteSheet::GetFrameCount(const Math::Vector2& textureSize) const
    {
        switch (m_slicing)
        {
        case SpriteSlicing::Single:
            return 1;
        case SpriteSlicing::Grid:
            return GetColumns(textureSize) * CellCount(textureSize.y, m_margin.y, m_cellSize.y, m_spacing.y);
        case SpriteSlicing::Custom:
            return static_cast<int32_t>(m_rectangles.size());
        }
        return 0;
    }

    std::optional<SpriteFrame> SpriteSheet::GetFrame(int32_t index, const Math::Vector2& textureSize) const
    {
        if (index < 0 || index >= GetFrameCount(textureSize))
        {
            return std::nullopt;
        }
        SpriteFrame frame{ {}, textureSize };
        if (m_slicing == SpriteSlicing::Grid)
        {
            int32_t columns = GetColumns(textureSize);
            float column = static_cast<float>(index % columns);
            float row = static_cast<float>(index / columns);
            frame = { { m_margin.x + column * (m_cellSize.x + m_spacing.x), m_margin.y + row * (m_cellSize.y + m_spacing.y) }, m_cellSize };
        }
        else if (m_slicing == SpriteSlicing::Custom)
        {
            const Math::Vector4& rectangle = m_rectangles[static_cast<size_t>(index)];
            frame = { { rectangle.x, rectangle.y }, { rectangle.z, rectangle.w } };
        }
        return IsInside(frame, textureSize) ? std::optional(frame) : std::nullopt;
    }

    int32_t SpriteSheet::FindFrame(const std::string& name) const
    {
        auto it = std::ranges::find(m_frameNames, name);
        return it == m_frameNames.end() ? -1 : static_cast<int32_t>(it - m_frameNames.begin());
    }

    uint64_t SpriteSheet::GetLayoutHash() const
    {
        const float values[] = { static_cast<float>(m_slicing), m_cellSize.x, m_cellSize.y, m_margin.x, m_margin.y, m_spacing.x, m_spacing.y };
        uint64_t hash = Core::HashBytes(values, sizeof(values));
        hash = Core::HashBytes(m_rectangles.data(), m_rectangles.size() * sizeof(Math::Vector4), hash);
        return Core::HashCombine(hash, Core::HashCombine(m_texture.guid.high, m_texture.guid.low));
    }
}
