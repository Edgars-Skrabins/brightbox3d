#include "Assets/AssetDatabase.h"
#include "Rendering/ReflectedAssetImporter.h"
#include "Sprites/SpriteAnimation.h"
#include "Sprites/SpriteSheet.h"

namespace DeimosForge::Sprites
{
    namespace
    {
        struct Registration
        {
            Registration()
            {
                Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
                database.RegisterImporter(Assets::AssetType::SpriteSheet, std::make_shared<Rendering::ReflectedAssetImporter<SpriteSheet>>(), DEIMOS_MODULE_NAME);
                database.RegisterImporter(Assets::AssetType::SpriteAnimation, std::make_shared<Rendering::ReflectedAssetImporter<SpriteAnimation>>(), DEIMOS_MODULE_NAME);
            }
        };

        Registration s_registration;
    }
}
