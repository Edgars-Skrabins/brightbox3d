#include "Rendering/SpriteUv.h"

#include "Rendering/SpriteSheet.h"

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr float EdgeInsetTexels = 0.02f;
    }

    SpriteUv MakeSpriteUv(const SpriteFrame& frame, const Math::Vector2& textureSize)
    {
        return {
            { (frame.position.x + EdgeInsetTexels) / textureSize.x, (frame.position.y + EdgeInsetTexels) / textureSize.y },
            { (frame.position.x + frame.size.x - EdgeInsetTexels) / textureSize.x, (frame.position.y + frame.size.y - EdgeInsetTexels) / textureSize.y }
        };
    }

    std::optional<Math::Vector2> LoadTextureSize(const SpriteSheet& sheet)
    {
        if (!sheet.m_texture.IsSet())
        {
            return std::nullopt;
        }
        Core::Result<std::shared_ptr<TextureAsset>> texture = sheet.m_texture.Load();
        if (!texture)
        {
            Assets::ReportLoadFailure(texture.GetError());
            return std::nullopt;
        }
        return Math::Vector2(static_cast<float>((*texture)->GetWidth()), static_cast<float>((*texture)->GetHeight()));
    }
}
