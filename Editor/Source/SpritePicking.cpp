#include "SpritePicking.h"

#include "Level/Level.h"
#include "Rendering/SpriteCollector.h"
#include "Rendering/SpriteRenderer.h"
#include "Rendering/SpriteUv.h"
#include "Rendering/TextureAsset.h"
#include "Rendering/Tilemap.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace BrightBox3D::Editor
{
    using Rendering::SpriteOrder;
    using Rendering::SpriteRenderer;
    using Rendering::SpriteSheet;
    using Rendering::Tilemap;

    namespace
    {
        constexpr uint8_t MinimumAlpha = 13;
        constexpr size_t PixelBytes = 4;
        constexpr size_t AlphaOffset = 3;

        struct SpriteHit
        {
            Math::Vector3 local;
            Math::Vector3 world;
        };

        std::optional<SpriteHit> HitPlane(const Math::Matrix4& world, const Math::Ray& ray)
        {
            Math::Matrix4 inverse = world.Inverse();
            Math::Vector3 origin = inverse.TransformPoint(ray.origin);
            Math::Vector3 direction = inverse.TransformDirection(ray.direction);
            if (std::abs(direction.z) < Math::Epsilon || -origin.z / direction.z < 0.0f)
            {
                return std::nullopt;
            }
            Math::Vector3 local = origin + direction * (-origin.z / direction.z);
            return SpriteHit{ local, world.TransformPoint(local) };
        }

        bool IsOpaque(const SpriteSheet* sheet, const Math::Vector2& uv)
        {
            auto texture = sheet ? sheet->m_texture.Load() : Core::Result<std::shared_ptr<Rendering::TextureAsset>>(std::shared_ptr<Rendering::TextureAsset>());
            if (!texture || !*texture || (*texture)->GetMips().empty() || (*texture)->GetPixelFormat() == Rendering::TexturePixelFormat::RGBA32Float)
            {
                return true;
            }
            const Rendering::TextureMip& mip = (*texture)->GetMips().front();
            uint32_t x = std::min(static_cast<uint32_t>(std::max(uv.x, 0.0f) * static_cast<float>(mip.width)), mip.width - 1);
            uint32_t y = std::min(static_cast<uint32_t>(std::max(uv.y, 0.0f) * static_cast<float>(mip.height)), mip.height - 1);
            return mip.pixels[(static_cast<size_t>(y) * mip.width + x) * PixelBytes + AlphaOffset] >= MinimumAlpha;
        }

        bool HitsSprite(const SpriteRenderer& renderer, const Math::Vector3& point)
        {
            std::optional<Rendering::SpriteQuad> quad = renderer.GetQuad();
            if (!quad || point.x < quad->minimum.x || point.y < quad->minimum.y || point.x > quad->maximum.x || point.y > quad->maximum.y)
            {
                return false;
            }
            float x = (point.x - quad->minimum.x) / (quad->maximum.x - quad->minimum.x);
            float y = (quad->maximum.y - point.y) / (quad->maximum.y - quad->minimum.y);
            return IsOpaque(quad->sheet.get(), { Math::Lerp(quad->uvMinimum.x, quad->uvMaximum.x, x), Math::Lerp(quad->uvMinimum.y, quad->uvMaximum.y, y) });
        }

        bool HitsTilemap(const Tilemap& tilemap, const SpriteHit& hit)
        {
            int32_t tile = tilemap.GetTile(tilemap.GetTilePosition(hit.world));
            if (tile == Rendering::EmptyTile)
            {
                return false;
            }
            auto tileSet = tilemap.GetTileSet().Load();
            auto sheet = tileSet ? (*tileSet)->m_sheet.Load() : Core::Result<std::shared_ptr<SpriteSheet>>(std::shared_ptr<SpriteSheet>());
            std::optional<Math::Vector2> size = sheet && *sheet ? Rendering::LoadTextureSize(**sheet) : std::nullopt;
            std::optional<Rendering::SpriteFrame> frame = size ? (*sheet)->GetFrame(tile, *size) : std::nullopt;
            if (!frame)
            {
                return false;
            }
            Math::Vector2 cell(hit.local.x / tilemap.GetCellSize().x, hit.local.y / tilemap.GetCellSize().y);
            Rendering::SpriteUv uv = Rendering::MakeSpriteUv(*frame, *size);
            return IsOpaque((*sheet).get(), { Math::Lerp(uv.minimum.x, uv.maximum.x, cell.x - std::floor(cell.x)), Math::Lerp(uv.maximum.y, uv.minimum.y, cell.y - std::floor(cell.y)) });
        }

        class SpritePicker
        {
        public:
            explicit SpritePicker(const Math::Ray& ray) : m_ray(ray) {}

            template <typename T, typename HitTest>
            void Test(const T& component, HitTest&& hits)
            {
                std::optional<SpriteHit> hit = HitPlane(component.GetTransform().GetWorldMatrix(), m_ray);
                if (!hit || !hits(*hit))
                {
                    return;
                }
                float nearness = -Math::Vector3::Dot(component.GetTransform().GetPosition() - m_ray.origin, m_ray.direction);
                SpriteOrder order{ Rendering::SortingLayers::Get().GetOrder(component.GetSortingLayer()), component.GetOrderInLayer(), nearness, component.GetOwner()->GetId().low, 0 };
                if (!result.object || order > m_order)
                {
                    m_order = order;
                    result = { component.GetOwner(), (hit->world - m_ray.origin).Length(), hit->world };
                }
            }

            PickResult result{ nullptr, std::numeric_limits<float>::max(), {} };

        private:
            Math::Ray m_ray;
            SpriteOrder m_order;
        };
    }

    PickResult PickSprite(const Level::Level& level, const Math::Ray& ray)
    {
        SpritePicker picker(ray);
        for (SpriteRenderer* renderer : level.FindComponentsOfType<SpriteRenderer>())
        {
            picker.Test(*renderer, [&](const SpriteHit& hit) { return HitsSprite(*renderer, hit.local); });
        }
        for (Tilemap* tilemap : level.FindComponentsOfType<Tilemap>())
        {
            picker.Test(*tilemap, [&](const SpriteHit& hit) { return HitsTilemap(*tilemap, hit); });
        }
        return picker.result;
    }
}
