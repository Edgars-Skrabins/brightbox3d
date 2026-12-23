#pragma once

#include "Math/Vector2.h"

#include <optional>

namespace BrightBox3D::Rendering
{
    class SpriteSheet;
    struct SpriteFrame;

    struct SpriteUv
    {
        Math::Vector2 minimum;
        Math::Vector2 maximum;
    };

    SpriteUv MakeSpriteUv(const SpriteFrame& frame, const Math::Vector2& textureSize);
    std::optional<Math::Vector2> LoadTextureSize(const SpriteSheet& sheet);
}
