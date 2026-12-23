#include "Rendering/RenderingImporters.h"

#include "Assets/AssetDatabase.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/MaterialAsset.h"
#include "Rendering/ReflectedAssetImporter.h"
#include "Rendering/SpriteAnimation.h"
#include "Rendering/TextureImporter.h"
#include "Rendering/TileSet.h"

#include <memory>

namespace BrightBox3D::Rendering
{
    void RegisterRenderingAssets()
    {
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        database.RegisterImporter(Assets::AssetType::Texture, std::make_shared<TextureImporter>());
        database.RegisterImporter(Assets::AssetType::Material, std::make_shared<ReflectedAssetImporter<MaterialAsset>>());
        database.RegisterImporter(Assets::AssetType::SpriteSheet, std::make_shared<ReflectedAssetImporter<SpriteSheet>>());
        database.RegisterImporter(Assets::AssetType::SpriteAnimation, std::make_shared<ReflectedAssetImporter<SpriteAnimation>>());
        database.RegisterImporter(Assets::AssetType::TileSet, std::make_shared<ReflectedAssetImporter<TileSet>>());
        BuiltinAssets::Register();
    }

    namespace
    {
        struct Registration
        {
            Registration()
            {
                RegisterRenderingAssets();
            }
        };

        Registration s_registration;
    }
}
