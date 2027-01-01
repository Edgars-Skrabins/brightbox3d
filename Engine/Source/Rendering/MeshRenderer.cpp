#include "Rendering/MeshRenderer.h"

namespace DeimosForge::Rendering
{
    void MeshRenderer::SetMaterial(size_t slot, const Assets::AssetReference<MaterialAsset>& material)
    {
        if (m_materials.size() <= slot)
        {
            m_materials.resize(slot + 1);
        }
        m_materials[slot] = material;
    }
}
