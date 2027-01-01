#pragma once

#include "Assets/AssetDatabase.h"
#include "Math/Color.h"
#include "Math/Vector2.h"
#include "Rendering/Categories.h"
#include "Rendering/TextureAsset.h"

namespace DeimosForge::Rendering
{
    DeimosEnum()
    enum class ShadingModel
    {
        Lit,
        Unlit
    };

    DeimosEnum()
    enum class BlendMode
    {
        Opaque,
        Masked,
        Transparent
    };

    DeimosClass()
    class MaterialAsset : public Assets::Asset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::Material;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Surface)
        ShadingModel m_shadingModel = ShadingModel::Lit;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Surface)
        BlendMode m_blendMode = BlendMode::Opaque;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Surface)
        float m_alphaCutoff = 0.5f;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Surface)
        bool m_doubleSided = false;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::BaseColor)
        Math::Color m_baseColor = Math::Color::White();

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::BaseColor)
        Assets::AssetReference<TextureAsset> m_baseColorMap;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Surface)
        float m_metallic = 0.0f;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Surface)
        float m_roughness = 0.5f;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Surface)
        Assets::AssetReference<TextureAsset> m_metallicRoughnessMap;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Normal)
        Assets::AssetReference<TextureAsset> m_normalMap;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Normal)
        float m_normalStrength = 1.0f;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Occlusion)
        Assets::AssetReference<TextureAsset> m_occlusionMap;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Emission)
        Math::Color m_emissiveColor = Math::Color::Black();

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Emission)
        float m_emissiveIntensity = 1.0f;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Emission)
        Assets::AssetReference<TextureAsset> m_emissiveMap;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Mapping)
        Math::Vector2 m_tiling{ 1.0f, 1.0f };

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Mapping)
        Math::Vector2 m_offset;
    };
}
