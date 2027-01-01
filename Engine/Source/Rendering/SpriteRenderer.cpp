#include "Rendering/SpriteRenderer.h"

#include "Rendering/SpriteUv.h"

#include <algorithm>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr float MinimumPixelsPerUnit = 0.001f;
    }

    std::optional<SpriteQuad> SpriteRenderer::GetQuad() const
    {
        if (!m_sheet.IsSet())
        {
            return SpriteQuad{ { -0.5f, -0.5f }, { 0.5f, 0.5f }, { 0.0f, 0.0f }, { 1.0f, 1.0f }, nullptr };
        }
        Core::Result<std::shared_ptr<SpriteSheet>> sheet = m_sheet.Load();
        if (!sheet)
        {
            Assets::ReportLoadFailure(sheet.GetError());
            return std::nullopt;
        }
        std::optional<Math::Vector2> textureSize = LoadTextureSize(**sheet);
        std::optional<SpriteFrame> frame = textureSize ? (*sheet)->GetFrame(m_frame, *textureSize) : std::nullopt;
        if (!frame)
        {
            return std::nullopt;
        }
        SpriteQuad quad;
        Math::Vector2 size = frame->size / std::max((*sheet)->m_pixelsPerUnit, MinimumPixelsPerUnit);
        quad.minimum = { -(*sheet)->m_pivot.x * size.x, -(*sheet)->m_pivot.y * size.y };
        quad.maximum = quad.minimum + size;
        SpriteUv uv = MakeSpriteUv(*frame, *textureSize);
        quad.uvMinimum = uv.minimum;
        quad.uvMaximum = uv.maximum;
        quad.sheet = *sheet;
        if (m_flipX)
        {
            std::swap(quad.uvMinimum.x, quad.uvMaximum.x);
        }
        if (m_flipY)
        {
            std::swap(quad.uvMinimum.y, quad.uvMaximum.y);
        }
        return quad;
    }
}
