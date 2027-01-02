#include "Rendering/SpriteItem.h"

#include "Rendering/GpuResourceCache.h"
#include "Rendering/RenderView.h"
#include "Rendering/SpriteSheet.h"

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr float SlabHalfDepth = 0.001f;
    }

    std::optional<SpriteMaterial> ResolveSpriteMaterial(GpuResourceCache& resources, const SpriteSheet* sheet, bool isLit)
    {
        SpriteMaterial material;
        material.isLit = isLit;
        material.texture = resources.GetWhiteTexture();
        material.sampler = resources.GetPointClampSampler();
        if (!sheet)
        {
            return material;
        }
        GpuTexture* texture = resources.GetTexture(sheet->m_texture.guid);
        if (!texture)
        {
            return std::nullopt;
        }
        material.texture = texture->texture.get();
        material.sampler = resources.GetSampler(texture->filter, texture->wrap);
        if (GpuTexture* normalMap = isLit ? resources.GetTexture(sheet->m_normalMap.guid) : nullptr)
        {
            material.normalMap = normalMap->texture.get();
        }
        return material;
    }

    void WriteSpriteQuad(SpriteVertex* vertices, const Math::Vector3 (&corners)[VerticesPerSprite], const Math::Vector2& uvMinimum, const Math::Vector2& uvMaximum, const Math::Color& color)
    {
        const Math::Vector2 uvs[VerticesPerSprite] = { { uvMinimum.x, uvMaximum.y }, { uvMinimum.x, uvMinimum.y }, { uvMaximum.x, uvMinimum.y }, { uvMaximum.x, uvMaximum.y } };
        for (uint32_t i = 0; i < VerticesPerSprite; ++i)
        {
            vertices[i] = { { corners[i].x, corners[i].y, corners[i].z }, { uvs[i].x, uvs[i].y }, { color.r, color.g, color.b, color.a } };
        }
    }

    bool IsSpriteVisible(const Math::Frustum& frustum, Math::Bounds bounds)
    {
        bounds.minimum.z -= SlabHalfDepth;
        bounds.maximum.z += SlabHalfDepth;
        return frustum.Intersects(bounds);
    }

    float GetSpriteNearness(const Math::Vector3& position, const RenderView& view)
    {
        return -view.view.TransformPoint(position).z;
    }
}
