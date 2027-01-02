#include "Rendering/RenderingImporters.h"

#include "Assets/AssetDatabase.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/MaterialAsset.h"
#include "Rendering/ReflectedAssetImporter.h"
#include "Rendering/TextureImporter.h"

#include <memory>

namespace DeimosForge::Rendering
{
    void RegisterRenderingAssets()
    {
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        database.RegisterImporter(Assets::AssetType::Texture, std::make_shared<TextureImporter>(), DEIMOS_MODULE_NAME);
        database.RegisterImporter(Assets::AssetType::Material, std::make_shared<ReflectedAssetImporter<MaterialAsset>>(), DEIMOS_MODULE_NAME);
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
