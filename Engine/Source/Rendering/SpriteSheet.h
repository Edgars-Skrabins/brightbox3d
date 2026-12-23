#pragma once

#include "Assets/AssetDatabase.h"
#include "Math/Vector2.h"
#include "Math/Vector4.h"
#include "Rendering/Categories.h"
#include "Rendering/TextureAsset.h"

#include <optional>
#include <string>
#include <vector>

namespace BrightBox3D::Rendering
{
    BrightEnum()
    enum class SpriteSlicing
    {
        Single,
        Grid,
        Custom
    };

    struct SpriteFrame
    {
        Math::Vector2 position;
        Math::Vector2 size;
    };

    BrightClass()
    class SpriteSheet : public Assets::Asset
    {
        BrightBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::SpriteSheet;

        bool IsPropertyVisible(const Reflection::PropertyInfo& property) const override;

        int32_t GetColumns(const Math::Vector2& textureSize) const;
        int32_t GetFrameCount(const Math::Vector2& textureSize) const;
        std::optional<SpriteFrame> GetFrame(int32_t index, const Math::Vector2& textureSize) const;
        int32_t FindFrame(const std::string& name) const;
        uint64_t GetLayoutHash() const;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Texture)
        Assets::AssetReference<TextureAsset> m_texture;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Texture)
        Assets::AssetReference<TextureAsset> m_normalMap;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        float m_pixelsPerUnit = 32.0f;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        Math::Vector2 m_pivot{ 0.5f, 0.5f };

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        SpriteSlicing m_slicing = SpriteSlicing::Single;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        Math::Vector2 m_cellSize{ 32.0f, 32.0f };

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        Math::Vector2 m_margin;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        Math::Vector2 m_spacing;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        std::vector<Math::Vector4> m_rectangles;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        std::vector<std::string> m_frameNames;
    };
}
