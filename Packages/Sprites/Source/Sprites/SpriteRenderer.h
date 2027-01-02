#pragma once

#include "Level/LevelObjectComponent.h"
#include "Math/Color.h"
#include "Math/Geometry.h"
#include "Rendering/Categories.h"
#include "Sprites/SortingLayers.h"
#include "Sprites/SpriteSheet.h"

#include <memory>
#include <optional>

namespace DeimosForge::Sprites
{
    struct SpriteQuad
    {
        Math::Vector2 minimum;
        Math::Vector2 maximum;
        Math::Vector2 uvMinimum;
        Math::Vector2 uvMaximum;
        std::shared_ptr<SpriteSheet> sheet;

        Math::Bounds GetBounds() const { return { { minimum.x, minimum.y, 0.0f }, { maximum.x, maximum.y, 0.0f } }; }
    };

    DeimosClass(.category = Categories::Sprite, .icon = Icon::Image)
    class SpriteRenderer : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        std::optional<SpriteQuad> GetQuad() const;

        const Assets::AssetReference<SpriteSheet>& GetSheet() const { return m_sheet; }
        void SetSheet(const Assets::AssetReference<SpriteSheet>& sheet) { m_sheet = sheet; }
        int32_t GetFrame() const { return m_frame; }
        void SetFrame(int32_t frame) { m_frame = frame; }
        const Math::Color& GetColor() const { return m_color; }
        void SetColor(const Math::Color& color) { m_color = color; }
        bool GetFlipX() const { return m_flipX; }
        void SetFlipX(bool flip) { m_flipX = flip; }
        bool GetFlipY() const { return m_flipY; }
        void SetFlipY(bool flip) { m_flipY = flip; }
        bool IsLit() const { return m_lit; }
        void SetLit(bool lit) { m_lit = lit; }
        int32_t GetSortingLayer() const { return m_sortingLayer; }
        void SetSortingLayer(int32_t layer) { m_sortingLayer = layer; }
        int32_t GetOrderInLayer() const { return m_orderInLayer; }
        void SetOrderInLayer(int32_t order) { m_orderInLayer = order; }

    private:
        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        Assets::AssetReference<SpriteSheet> m_sheet;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        int32_t m_frame = 0;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        Math::Color m_color = Math::Color::White();

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        bool m_flipX = false;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sprite)
        bool m_flipY = false;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Lighting)
        bool m_lit = false;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sorting, .choices = Choices::SortingLayer)
        int32_t m_sortingLayer = SortingLayers::DefaultId;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Sorting)
        int32_t m_orderInLayer = 0;
    };
}
