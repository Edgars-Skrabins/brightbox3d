#include "Rendering/ShadowViewContents.h"

#include "Rendering/DrawCollector.h"
#include "Rendering/GpuResourceCache.h"
#include "Rendering/ShaderLibrary.h"

#include <algorithm>

namespace BrightBox3D::Rendering
{
    namespace
    {
        ShadowCaster DescribeCaster(const DrawItem& item)
        {
            ShadowCaster caster;
            caster.mesh = item.mesh;
            caster.subMesh = item.subMesh;
            caster.world = item.world;
            const MaterialBinding& material = item.material;
            if (material.IsMasked())
            {
                caster.cutout.alpha = material.baseColor[3];
                caster.cutout.cutoff = material.surface[3];
                std::ranges::copy(material.uvTransform, caster.cutout.uvTransform.begin());
                caster.cutout.texture = material.textures[BaseColorSlot];
                caster.cutout.sampler = material.samplers[BaseColorSlot];
            }
            return caster;
        }
    }

    ShadowViewContents DescribeShadowView(const Math::Matrix4& viewProjection, const ShadowTile& tile, const std::vector<const DrawItem*>& casters, const GpuResourceCache& resources, const ShaderLibrary& shaders)
    {
        ShadowViewContents contents;
        contents.viewProjection = viewProjection;
        contents.tile = tile;
        contents.resourceRevision = resources.GetRevision();
        contents.shaderRevision = shaders.GetRevision();
        contents.casters.reserve(casters.size());
        for (const DrawItem* item : casters)
        {
            contents.casters.push_back(DescribeCaster(*item));
        }
        return contents;
    }
}
