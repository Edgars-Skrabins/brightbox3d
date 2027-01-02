#pragma once

#include "Assets/AssetDatabase.h"
#include "Math/Vector2.h"
#include "Math/Vector4.h"
#include "Rendering/TextureAsset.h"
#include "Sprites/Categories.h"

#include <optional>
#include <string>
#include <vector>

namespace DeimosForge::Sprites
{
    DeimosEnum()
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

    DeimosClass()
    class SpriteSheet : public Assets::Asset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::SpriteSheet;

        bool IsPropertyVisible(const Reflection::PropertyInfo& property) const override;

        int32_t GetColumns(const Math::Vector2& textureSize) const;
        int32_t GetFrameCount(const Math::Vector2& textureSize) const;
        std::optional<SpriteFrame> GetFrame(int32_t index, const Math::Vector2& textureSize) const;
        int32_t FindFrame(const std::string& name) const;
        uint64_t GetLayoutHash() const;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Texture)
        Assets::AssetReference<Rendering::TextureAsset> m_texture;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Texture)
        Assets::AssetReference<Rendering::TextureAsset> m_normalMap;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        float m_pixelsPerUnit = 32.0f;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        Math::Vector2 m_pivot{ 0.5f, 0.5f };

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        SpriteSlicing m_slicing = SpriteSlicing::Single;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        Math::Vector2 m_cellSize{ 32.0f, 32.0f };

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        Math::Vector2 m_margin;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        Math::Vector2 m_spacing;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        std::vector<Math::Vector4> m_rectangles;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Slicing)
        std::vector<std::string> m_frameNames;
    };
}
