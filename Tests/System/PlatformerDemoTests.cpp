#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Framework/Camera.h"
#include "Framework/PlayerStart.h"
#include "Level/LevelSerializer.h"
#include "Physics/Collider.h"
#include "Physics/Rigidbody.h"
#include "Reflection/TypeRegistry.h"
#include "Rendering/Light.h"
#include "Rendering/TextureImportSettings.h"
#include "Serialization/ObjectSerializer.h"
#include "Sprites/SpriteAnimator.h"
#include "Sprites/SpriteRenderer.h"
#include "System/SampleProjectTests.h"
#include "TileBrush.h"
#include "Tilemaps/Tilemap.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using DeimosForge::Level::LevelObject;
using DeimosForge::Tests::FindAsset;

namespace
{
    const Tests::SampleDescription Platformer{
        .name = "PlatformerDemo",
        .kind = Runtime::ProjectKind::Game2D,
        .packages = { { .name = "Physics" }, { .name = "Sprites", .features = { "Tilemaps" } } },
        .copiedFolders = { "Scripts", "Assets/Art" },
        .authoredFolders = { "Assets/Art", "Assets/Sprites", "Assets/Levels", "Assets/Prefabs" },
        .gameplayTypes = { "PlatformerHero", "PlatformerPatrol", "PlatformerCoin" },
        .logLines = { "Hero spawned", "Hero landed", "Coin collected" }
    };

    constexpr int32_t Grass = 0;
    constexpr int32_t Dirt = 1;
    constexpr int32_t Brick = 2;
    constexpr int32_t Crate = 3;
    constexpr int32_t Reeds = 4;
    constexpr int32_t Flower = 5;
    constexpr int32_t Torch = 7;
    constexpr float PixelsPerUnit = 16.0f;

    Core::Guid SaveAsset(const Assets::Asset& asset, const std::string& path)
    {
        Serialization::JsonDocument document;
        Serialization::SerializeProperties(asset, document, document.GetAllocator());
        return Assets::AssetDatabase::Get().CreateJsonAsset(path, document);
    }

    Assets::AssetReference<Sprites::SpriteSheet> SaveSheet(const std::string& name, Sprites::SpriteSlicing slicing, const Core::Guid& normalMap = {})
    {
        Sprites::SpriteSheet sheet;
        sheet.m_texture.guid = FindAsset("Art/" + name + ".png");
        sheet.m_normalMap.guid = normalMap;
        sheet.m_pixelsPerUnit = PixelsPerUnit;
        sheet.m_slicing = slicing;
        sheet.m_cellSize = { PixelsPerUnit, PixelsPerUnit };
        return Assets::AssetReference<Sprites::SpriteSheet>(SaveAsset(sheet, "Sprites/" + name + ".spritesheet"));
    }

    Core::Guid SaveAnimation(const std::string& name, const Assets::AssetReference<Sprites::SpriteSheet>& sheet, float framesPerSecond, std::vector<int32_t> frames)
    {
        Sprites::SpriteAnimation animation;
        animation.m_sheet = sheet;
        animation.m_framesPerSecond = framesPerSecond;
        animation.m_frames = std::move(frames);
        return SaveAsset(animation, "Sprites/" + name + ".spriteanimation");
    }

    void ImportAsNormalMap(const Core::Guid& texture)
    {
        Rendering::TextureImportSettings settings;
        settings.srgb = false;
        settings.normalMap = true;
        ASSERT_TRUE(Assets::AssetDatabase::Get().SaveImportSettings(texture, settings));
    }

    void SetReference(Reflection::EngineObject& object, const char* property, const Core::Guid& guid)
    {
        *static_cast<Core::Guid*>(object.GetType().FindProperty(property)->GetValuePointer(&object)) = guid;
    }

    Sprites::SpriteRenderer& AddSprite(LevelObject& object, const Assets::AssetReference<Sprites::SpriteSheet>& sheet, int32_t order)
    {
        auto* sprite = *object.AddComponent<Sprites::SpriteRenderer>();
        sprite->SetSheet(sheet);
        sprite->SetLit(true);
        sprite->SetOrderInLayer(order);
        return *sprite;
    }

    LevelObject* AddObject(Level::Level& level, const std::string& name, const Math::Vector3& position)
    {
        LevelObject* object = *level.CreateObject(LevelObject::StaticType());
        object->SetName(name);
        object->GetTransform().SetLocalPosition(position);
        return object;
    }

    Core::Guid AuthorHero(const Assets::AssetReference<Sprites::SpriteSheet>& sheet)
    {
        Level::Level authoring;
        LevelObject* hero = *authoring.CreateObject(*Reflection::TypeRegistry::Find("PlatformerHero"));
        hero->SetName("Hero");
        SetReference(*hero, "m_idle", SaveAnimation("HeroIdle", sheet, 3.0f, { 0, 1 }));
        SetReference(*hero, "m_run", SaveAnimation("HeroRun", sheet, 10.0f, { 2, 3, 4, 5 }));
        AddSprite(*hero, sheet, 5);
        EXPECT_TRUE(Tests::Succeeded(hero->AddComponent<Sprites::SpriteAnimator>()));
        hero->AddComponent<Physics::Collider>()->SetSize({ 0.6f, 1.0f, 1.0f });
        hero->AddComponent<Physics::Rigidbody>()->SetFreezeRotation(true);
        auto* camera = *authoring.CreateObject<Framework::Camera>(nullptr, hero);
        camera->SetName("HeroCamera");
        camera->ConfigureFor2D();
        camera->SetOrthographicSize(11.0f);
        camera->GetTransform().SetLocalPosition({ 0.0f, 2.5f, Framework::Camera::Default2DDepth });
        Serialization::JsonDocument document;
        Level::LevelSerializer::MakeLevelObjectDocument(*hero, document, Assets::AssetType::LevelObjectVariant);
        return Assets::AssetDatabase::Get().CreateJsonAsset("Prefabs/Hero.variant", document);
    }

    void AuthorTiles(Level::Level& level, const Assets::AssetReference<Sprites::SpriteSheet>& sheet)
    {
        namespace Brush = Editor::TileBrush;
        Tilemaps::TileSet tileSet;
        tileSet.m_sheet = sheet;
        for (int32_t tile : { Grass, Dirt, Brick, Crate })
        {
            tileSet.ToggleSolid(tile);
        }
        auto* tilemap = *AddObject(level, "Ground", {})->AddComponent<Tilemaps::Tilemap>();
        tilemap->GetOwner()->AddComponent<Physics::Collider>()->SetShape(Physics::ColliderShape::Tilemap);
        tilemap->SetTileSet(Assets::AssetReference<Tilemaps::TileSet>(SaveAsset(tileSet, "Sprites/Tiles.tileset")));
        tilemap->SetLit(true);
        Brush::Apply(*tilemap, Brush::Rectangle({ -20, -4 }, { 20, -2 }), Dirt);
        Brush::Apply(*tilemap, Brush::Rectangle({ -20, -1 }, { 20, -1 }), Grass);
        Brush::Apply(*tilemap, Brush::Rectangle({ 3, 2 }, { 6, 2 }), Brick);
        Brush::Apply(*tilemap, Brush::Rectangle({ -8, 3 }, { -5, 3 }), Brick);
        Brush::Apply(*tilemap, { { 5, 0 }, { 6, 0 }, { 6, 1 }, { -20, 0 }, { -20, 1 }, { 20, 0 }, { 20, 1 } }, Crate);
        Brush::Apply(*tilemap, { { -4, 0 }, { -3, 0 }, { 8, 0 } }, Reeds);
        Brush::Apply(*tilemap, { { -1, 0 }, { 2, 0 } }, Flower);
        Brush::Apply(*tilemap, { { 3, 0 }, { -6, 4 } }, Torch);
    }

    void AddTorchLight(Level::Level& level, const Math::Vector3& position)
    {
        auto* light = *AddObject(level, "TorchLight", position)->AddComponent<Rendering::Light>();
        light->SetLightType(Rendering::LightType::Point);
        light->SetColor({ 1.0f, 0.62f, 0.25f, 1.0f });
        light->SetIntensity(12.0f);
        light->SetRange(7.0f);
        light->SetCastShadows(false);
    }
}

class PlatformerSystemTests : public Tests::SampleProjectTests
{
protected:
    PlatformerSystemTests() : SampleProjectTests(Platformer) {}

    void AuthorLevel(Level::Level& level) override
    {
        Core::Guid normalMap = FindAsset("Art/TilesNormal.png");
        ImportAsNormalMap(normalMap);
        auto heroSheet = SaveSheet("Hero", Sprites::SpriteSlicing::Grid);
        auto coinSheet = SaveSheet("Coin", Sprites::SpriteSlicing::Grid);
        m_context->GetProjectService().GetProject().SetSortingLayers({ { 1, "Background" }, { Sprites::SortingLayers::DefaultId, "Default" } });
        ASSERT_TRUE(m_context->GetProjectService().GetProject().Save());
        level.DestroyObjectImmediate(level.FindObjectByName("Camera"));
        AuthorGameplaySettings(level, AuthorHero(heroSheet), "GameModeBase", {});
        AuthorTiles(level, SaveSheet("Tiles", Sprites::SpriteSlicing::Grid, normalMap));
        LevelObject* start = *level.CreateObject(Framework::PlayerStart::StaticType());
        start->SetName("PlayerStart");
        start->GetTransform().SetLocalPosition({ 0.0f, 3.0f, 0.0f });
        for (float x : { -16.0f, 0.0f, 16.0f })
        {
            LevelObject* hills = AddObject(level, "Hills", { x, 2.5f, 5.0f });
            AddSprite(*hills, SaveHills(), 0).SetSortingLayer(1);
        }
        Core::Guid spin = SaveAnimation("CoinSpin", coinSheet, 8.0f, { 0, 1, 2, 3 });
        for (const Math::Vector3& position : { Math::Vector3(0.0f, 0.6f, 0.0f), Math::Vector3(4.5f, 3.6f, 0.0f), Math::Vector3(-7.5f, 4.6f, 0.0f) })
        {
            AddCoin(level, coinSheet, spin, position);
        }
        LevelObject* walker = AddObject(level, "Walker", { -4.0f, 0.5f, 0.0f });
        AddSprite(*walker, heroSheet, 3).SetColor({ 0.5f, 1.0f, 0.6f, 1.0f });
        SetReference(**walker->AddComponent<Sprites::SpriteAnimator>(), "m_animation", FindAsset("Sprites/HeroRun.spriteanimation"));
        ASSERT_TRUE(walker->AddComponent(*Reflection::TypeRegistry::Find("PlatformerPatrol")));
        AddTorchLight(level, { 3.5f, 0.9f, -1.0f });
        AddTorchLight(level, { -5.5f, 4.9f, -1.0f });
        LevelObject* moon = AddObject(level, "Moon", { 0.0f, 8.0f, 0.0f });
        moon->GetTransform().SetLocalEulerAngles({ 40.0f, 20.0f, 0.0f });
        auto* moonLight = *moon->AddComponent<Rendering::Light>();
        moonLight->SetLightType(Rendering::LightType::Directional);
        moonLight->SetColor({ 0.65f, 0.75f, 1.0f, 1.0f });
        moonLight->SetIntensity(1.6f);
        moonLight->SetCastShadows(false);
    }

private:
    Assets::AssetReference<Sprites::SpriteSheet> SaveHills()
    {
        Core::Guid existing = FindAsset("Sprites/Hills.spritesheet");
        return existing.IsValid() ? Assets::AssetReference<Sprites::SpriteSheet>(existing) : SaveSheet("Hills", Sprites::SpriteSlicing::Single);
    }

    void AddCoin(Level::Level& level, const Assets::AssetReference<Sprites::SpriteSheet>& sheet, const Core::Guid& animation, const Math::Vector3& position)
    {
        LevelObject* coin = AddObject(level, "Coin", position);
        AddSprite(*coin, sheet, 2).SetLit(false);
        SetReference(**coin->AddComponent<Sprites::SpriteAnimator>(), "m_animation", animation);
        auto* collider = *coin->AddComponent<Physics::Collider>();
        collider->SetSize({ 0.6f, 0.6f, 1.0f });
        collider->SetTrigger(true);
        ASSERT_TRUE(coin->AddComponent(*Reflection::TypeRegistry::Find("PlatformerCoin")));
    }
};

TEST_F(PlatformerSystemTests, PlatformerDemoAuthorsBuildsAndRunsPackagedGame)
{
    AuthorBuildAndRun();
}
