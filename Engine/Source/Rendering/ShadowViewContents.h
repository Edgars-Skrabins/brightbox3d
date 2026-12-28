#pragma once

#include "Math/Matrix4.h"
#include "Rendering/ShadowAtlasAllocator.h"

#include <array>
#include <cstdint>
#include <vector>

namespace BrightBox3D::RHI
{
    class Sampler;
    class Texture;
}

namespace BrightBox3D::Rendering
{
    class GpuResourceCache;
    class ShaderLibrary;
    struct DrawItem;
    struct GpuMesh;

    struct ShadowCutout
    {
        float alpha = 0.0f;
        float cutoff = 0.0f;
        std::array<float, 4> uvTransform{};
        const RHI::Texture* texture = nullptr;
        const RHI::Sampler* sampler = nullptr;

        bool operator==(const ShadowCutout& other) const = default;
    };

    struct ShadowCaster
    {
        const GpuMesh* mesh = nullptr;
        uint32_t subMesh = 0;
        Math::Matrix4 world;
        ShadowCutout cutout;

        bool operator==(const ShadowCaster& other) const = default;
    };

    struct ShadowViewContents
    {
        Math::Matrix4 viewProjection;
        ShadowTile tile;
        uint64_t resourceRevision = 0;
        uint64_t shaderRevision = 0;
        std::vector<ShadowCaster> casters;

        bool operator==(const ShadowViewContents& other) const = default;
    };

    ShadowViewContents DescribeShadowView(const Math::Matrix4& viewProjection, const ShadowTile& tile, const std::vector<const DrawItem*>& casters, const GpuResourceCache& resources, const ShaderLibrary& shaders);
}
