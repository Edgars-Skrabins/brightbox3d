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
        .gameplayTypes = { "PlatformerHero", "PlatformerPatrol", "PlatformerCoin", "PlatformerGoal" },
        .logLines = { "Hero spawned", "Hero landed", "Coins: 1", "Coins: 2" },
        .furtherLevels = { "Cave" },
        .input = R"([{ "frame": 45, "key": "A", "down": true }])"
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

    Assets::AssetReference<Tilemaps::TileSet> SaveTileSet(const Assets::AssetReference<Sprites::SpriteSheet>& sheet)
    {
        Tilemaps::TileSet tileSet;
        tileSet.m_sheet = sheet;
        for (int32_t tile : { Grass, Dirt, Brick, Crate })
        {
            tileSet.ToggleSolid(tile);
        }
        return Assets::AssetReference<Tilemaps::TileSet>(SaveAsset(tileSet, "Sprites/Tiles.tileset"));
    }

    Tilemaps::Tilemap& AddGround(Level::Level& level, const Assets::AssetReference<Tilemaps::TileSet>& tileSet)
    {
        auto* tilemap = *AddObject(level, "Ground", {})->AddComponent<Tilemaps::Tilemap>();
        tilemap->GetOwner()->AddComponent<Physics::Collider>()->SetShape(Physics::ColliderShape::Tilemap);
        tilemap->SetTileSet(tileSet);
        tilemap->SetLit(true);
        return *tilemap;
    }

    void AuthorTiles(Level::Level& level, const Assets::AssetReference<Tilemaps::TileSet>& tileSet)
    {
        namespace Brush = Editor::TileBrush;
        Tilemaps::Tilemap& tilemap = AddGround(level, tileSet);
        Brush::Apply(tilemap, Brush::Rectangle({ -20, -4 }, { 20, -2 }), Dirt);
        Brush::Apply(tilemap, Brush::Rectangle({ -20, -1 }, { 20, -1 }), Grass);
        Brush::Apply(tilemap, Brush::Rectangle({ 3, 2 }, { 6, 2 }), Brick);
        Brush::Apply(tilemap, Brush::Rectangle({ -8, 3 }, { -5, 3 }), Brick);
        Brush::Apply(tilemap, { { 5, 0 }, { 6, 0 }, { 6, 1 }, { -20, 0 }, { -20, 1 }, { 20, 0 }, { 20, 1 } }, Crate);
        Brush::Apply(tilemap, { { -4, 0 }, { -3, 0 }, { 8, 0 } }, Reeds);
        Brush::Apply(tilemap, { { -1, 0 }, { 2, 0 } }, Flower);
        Brush::Apply(tilemap, { { 3, 0 }, { -6, 4 } }, Torch);
    }

    void AuthorCaveTiles(Level::Level& level, const Assets::AssetReference<Tilemaps::TileSet>& tileSet)
    {
        namespace Brush = Editor::TileBrush;
        Tilemaps::Tilemap& tilemap = AddGround(level, tileSet);
        Brush::Apply(tilemap, Brush::Rectangle({ -14, -4 }, { 14, -1 }), Brick);
        Brush::Apply(tilemap, Brush::Rectangle({ -14, 8 }, { 14, 10 }), Brick);
        Brush::Apply(tilemap, Brush::Rectangle({ -14, 0 }, { -12, 7 }), Brick);
        Brush::Apply(tilemap, Brush::Rectangle({ 12, 0 }, { 14, 7 }), Brick);
        Brush::Apply(tilemap, Brush::Rectangle({ 4, 2 }, { 7, 2 }), Brick);
        Brush::Apply(tilemap, { { -7, 0 }, { 2, 0 }, { 9, 0 } }, Torch);
    }

    void AddPlayerStart(Level::Level& level, const Math::Vector3& position)
    {
        LevelObject* start = *level.CreateObject(Framework::PlayerStart::StaticType());
        start->SetName("PlayerStart");
        start->GetTransform().SetLocalPosition(position);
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

    void AuthorFurtherLevel(Level::Level& level) override
    {
        AuthorSharedAssets();
        level.DestroyObjectImmediate(level.FindObjectByName("Camera"));
        AuthorGameplaySettings(level, m_hero, "GameModeBase", {});
        AuthorCaveTiles(level, m_tileSet);
        AddPlayerStart(level, { 0.0f, 1.5f, 0.0f });
        for (const Math::Vector3& position : { Math::Vector3(0.0f, 1.5f, 0.0f), Math::Vector3(5.5f, 3.6f, 0.0f) })
        {
            AddCoin(level, position);
        }
        AddTorchLight(level, { -6.5f, 0.9f, -1.0f });
        AddTorchLight(level, { 2.5f, 0.9f, -1.0f });
        AddTorchLight(level, { 9.5f, 0.9f, -1.0f });
    }

    void AuthorLevel(Level::Level& level) override
    {
        m_context->GetProjectService().GetProject().SetSortingLayers({ { 1, "Background" }, { Sprites::SortingLayers::DefaultId, "Default" } });
        ASSERT_TRUE(m_context->GetProjectService().GetProject().Save());
        level.DestroyObjectImmediate(level.FindObjectByName("Camera"));
        AuthorGameplaySettings(level, m_hero, "GameModeBase", {});
        AuthorTiles(level, m_tileSet);
        AddPlayerStart(level, { 0.0f, 3.0f, 0.0f });
        AddGoal(level, { -8.0f, 1.0f, 0.0f });
        for (float x : { -16.0f, 0.0f, 16.0f })
        {
            LevelObject* hills = AddObject(level, "Hills", { x, 2.5f, 5.0f });
            AddSprite(*hills, SaveHills(), 0).SetSortingLayer(1);
        }
        for (const Math::Vector3& position : { Math::Vector3(0.0f, 0.6f, 0.0f), Math::Vector3(4.5f, 3.6f, 0.0f), Math::Vector3(-7.5f, 4.6f, 0.0f) })
        {
            AddCoin(level, position);
        }
        LevelObject* walker = AddObject(level, "Walker", { -4.0f, 0.5f, 0.0f });
        AddSprite(*walker, m_heroSheet, 3).SetColor({ 0.5f, 1.0f, 0.6f, 1.0f });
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
    void AuthorSharedAssets()
    {
        Core::Guid normalMap = FindAsset("Art/TilesNormal.png");
        ImportAsNormalMap(normalMap);
        m_heroSheet = SaveSheet("Hero", Sprites::SpriteSlicing::Grid);
        m_coinSheet = SaveSheet("Coin", Sprites::SpriteSlicing::Grid);
        m_tileSheet = SaveSheet("Tiles", Sprites::SpriteSlicing::Grid, normalMap);
        m_tileSet = SaveTileSet(m_tileSheet);
        m_hero = AuthorHero(m_heroSheet);
        m_coinSpin = SaveAnimation("CoinSpin", m_coinSheet, 8.0f, { 0, 1, 2, 3 });
    }

    Assets::AssetReference<Sprites::SpriteSheet> SaveHills()
    {
        Core::Guid existing = FindAsset("Sprites/Hills.spritesheet");
        return existing.IsValid() ? Assets::AssetReference<Sprites::SpriteSheet>(existing) : SaveSheet("Hills", Sprites::SpriteSlicing::Single);
    }

    LevelObject* AddTrigger(Level::Level& level, const std::string& name, const Math::Vector3& position, const Math::Vector3& size)
    {
        LevelObject* object = AddObject(level, name, position);
        auto* collider = *object->AddComponent<Physics::Collider>();
        collider->SetSize(size);
        collider->SetTrigger(true);
        return object;
    }

    void AddCoin(Level::Level& level, const Math::Vector3& position)
    {
        LevelObject* coin = AddTrigger(level, "Coin", position, { 0.6f, 0.6f, 1.0f });
        AddSprite(*coin, m_coinSheet, 2).SetLit(false);
        SetReference(**coin->AddComponent<Sprites::SpriteAnimator>(), "m_animation", m_coinSpin);
        ASSERT_TRUE(coin->AddComponent(*Reflection::TypeRegistry::Find("PlatformerCoin")));
    }

    void AddGoal(Level::Level& level, const Math::Vector3& position)
    {
        LevelObject* goal = AddTrigger(level, "Goal", position, { 0.5f, 1.0f, 1.0f });
        goal->GetTransform().SetLocalScale({ 2.0f, 2.0f, 1.0f });
        Sprites::SpriteRenderer& sprite = AddSprite(*goal, m_tileSheet, 1);
        sprite.SetFrame(Crate);
        sprite.SetColor({ 0.2f, 0.25f, 0.45f, 1.0f });
        Core::Result<Level::LevelObjectComponent*> component = goal->AddComponent(*Reflection::TypeRegistry::Find("PlatformerGoal"));
        ASSERT_TRUE(Tests::Succeeded(component));
        SetReference(**component, "m_nextLevel", FindAsset("Levels/Cave.level"));
    }

    Assets::AssetReference<Sprites::SpriteSheet> m_heroSheet;
    Assets::AssetReference<Sprites::SpriteSheet> m_coinSheet;
    Assets::AssetReference<Sprites::SpriteSheet> m_tileSheet;
    Assets::AssetReference<Tilemaps::TileSet> m_tileSet;
    Core::Guid m_hero;
    Core::Guid m_coinSpin;
};

TEST_F(PlatformerSystemTests, PlatformerDemoAuthorsBuildsAndRunsPackagedGame)
{
    AuthorBuildAndRun();
}
