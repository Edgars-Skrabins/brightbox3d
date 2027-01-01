#pragma once

#include "Assets/JsonAsset.h"

namespace DeimosForge::Level
{
    DeimosClass()
    class LevelAsset : public Assets::JsonAsset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::Level;
    };

    DeimosClass()
    class LevelCollectionAsset : public Assets::JsonAsset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::LevelCollection;
    };

    DeimosClass()
    class LevelObjectVariantAsset : public Assets::JsonAsset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::LevelObjectVariant;

        const Serialization::JsonValue* GetRoot() const;
        Core::Guid GetParentTemplate() const;
    };

    DeimosClass()
    class LevelObjectTemplateAsset : public Assets::JsonAsset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::LevelObjectTemplate;

        const Serialization::JsonValue* GetRoot() const;
    };

    void RegisterLevelAssetImporters();
}
