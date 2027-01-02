#include "Common/TestUtilities.h"
#include "Framework/Camera.h"
#include "Framework/PlayerStart.h"
#include "Level/LevelSerializer.h"
#include "Physics/Collider.h"
#include "Physics/Rigidbody.h"
#include "Reflection/TypeRegistry.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/Light.h"
#include "Rendering/MeshRenderer.h"
#include "System/SampleProjectTests.h"
#include "UI/CameraScreen.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace DeimosForge;
using DeimosForge::Tests::FindAsset;
using DeimosForge::Level::LevelObject;

namespace
{
    const Tests::SampleDescription Arena{
        .name = "ArenaDemo",
        .kind = Runtime::ProjectKind::Game3D,
        .packages = { { .name = "Physics" }, { .name = "UI" } },
        .copiedFolders = { "Scripts", "Assets/UI", "Assets/Materials" },
        .authoredFolders = { "Assets/Levels", "Assets/Prefabs" },
        .gameplayTypes = { "ArenaPlayer", "ArenaGameMode", "ArenaGameState", "ArenaLevelBehavior" },
        .logLines = { "Game started with GameMode 'ArenaGameMode'", "Arena ready" }
    };

    LevelObject* AddPrimitive(Level::Level& level, const Core::Guid& model, const std::string& name, const Math::Vector3& position, const Math::Vector3& scale, const Core::Guid& material, LevelObject* parent = nullptr)
    {
        LevelObject* object = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
        object->SetName(name);
        object->GetTransform().SetLocalPosition(position);
        object->GetTransform().SetLocalScale(scale);
        auto* renderer = *object->AddComponent<Rendering::MeshRenderer>();
        renderer->SetModel(Assets::AssetReference<Geometry::ModelAsset>(model));
        renderer->SetMaterial(0, Assets::AssetReference<Rendering::MaterialAsset>(material));
        return object;
    }

    Core::Guid AuthorPlayer(const Reflection::TypeInfo& playerType)
    {
        Level::Level authoring;
        LevelObject* hero = *authoring.CreateObject(playerType);
        hero->SetName("Player");
        auto* body = *hero->AddComponent<Physics::Collider>();
        body->SetSize({ 0.8f, 1.8f, 0.8f });
        body->SetCenter({ 0.0f, 0.9f, 0.0f });
        hero->AddComponent<Physics::Rigidbody>()->SetMotionType(Physics::MotionType::Kinematic);
        AddPrimitive(authoring, Rendering::BuiltinAssets::Capsule(), "Body", { 0.0f, 0.9f, 0.0f }, { 0.8f, 0.9f, 0.8f }, FindAsset("Materials/Hero.material"), hero);
        auto* camera = *authoring.CreateObject<Framework::Camera>(nullptr, hero);
        camera->SetName("PlayerCamera");
        camera->GetTransform().SetLocalPosition({ 0.0f, 2.2f, -5.0f });
        (*camera->AddComponent<UI::CameraScreen>())->SetScreen(Assets::AssetReference<UI::ScreenAsset>(FindAsset("UI/Hud.screen.xml")));
        Serialization::JsonDocument document;
        Level::LevelSerializer::MakeLevelObjectDocument(*hero, document, Assets::AssetType::LevelObjectVariant);
        return Assets::AssetDatabase::Get().CreateJsonAsset("Prefabs/Player.variant", document);
    }

    void AuthorArena(Level::Level& level)
    {
        Core::Guid floorMaterial = FindAsset("Materials/Floor.material");
        Core::Guid crateMaterial = FindAsset("Materials/Crate.material");
        Core::Guid metalMaterial = FindAsset("Materials/Metal.material");
        level.DestroyObjectImmediate(level.FindObjectByName("Ground"));
        LevelObject* floor = AddPrimitive(level, Rendering::BuiltinAssets::Plane(), "Floor", { 0, 0, 0 }, { 3, 1, 3 }, floorMaterial);
        auto* floorCollider = *floor->AddComponent<Physics::Collider>();
        floorCollider->SetSize({ 10.0f, 0.2f, 10.0f });
        floorCollider->SetCenter({ 0.0f, -0.1f, 0.0f });
        for (int i = 0; i < 4; ++i)
        {
            float angle = static_cast<float>(i) * Math::HalfPi;
            Math::Vector3 position(std::sin(angle) * 15.0f, 1.5f, std::cos(angle) * 15.0f);
            LevelObject* wall = AddPrimitive(level, Rendering::BuiltinAssets::Cube(), "Wall", position, { 30.0f, 3.0f, 0.5f }, metalMaterial);
            wall->GetTransform().SetLocalEulerAngles({ 0.0f, angle * Math::RadiansToDegrees, 0.0f });
            EXPECT_TRUE(Tests::Succeeded(wall->AddComponent<Physics::Collider>()));
        }
        for (int i = 0; i < 12; ++i)
        {
            Math::Vector3 position(-4.0f + static_cast<float>(i % 4) * 2.2f, 1.0f + static_cast<float>(i / 4) * 1.6f, 5.0f + static_cast<float>(i % 3) * 0.4f);
            LevelObject* crate = AddPrimitive(level, Rendering::BuiltinAssets::Cube(), "Crate", position, { 1, 1, 1 }, crateMaterial);
            crate->GetTransform().SetLocalEulerAngles({ 0.0f, static_cast<float>(i * 17), 0.0f });
            EXPECT_TRUE(Tests::Succeeded(crate->AddComponent<Physics::Collider>()));
            crate->AddComponent<Physics::Rigidbody>()->SetMass(2.0f);
        }
        LevelObject* orb = AddPrimitive(level, Rendering::BuiltinAssets::Sphere(), "Orb", { 4.0f, 1.2f, 2.0f }, { 1.4f, 1.4f, 1.4f }, metalMaterial);
        (*orb->AddComponent<Physics::Collider>())->SetShape(Physics::ColliderShape::Sphere);
        LevelObject* lamp = *level.CreateObject(LevelObject::StaticType());
        lamp->SetName("Lamp");
        lamp->GetTransform().SetLocalPosition({ 3.0f, 2.5f, 1.0f });
        auto* lampLight = *lamp->AddComponent<Rendering::Light>();
        lampLight->SetLightType(Rendering::LightType::Point);
        lampLight->SetColor({ 1.0f, 0.6f, 0.25f, 1.0f });
        lampLight->SetIntensity(40.0f);
        lampLight->SetRange(8.0f);
        LevelObject* start = *level.CreateObject(Framework::PlayerStart::StaticType());
        start->SetName("PlayerStart");
        start->GetTransform().SetLocalPosition({ 0.0f, 0.0f, -4.0f });
    }
}

class SystemTests : public Tests::SampleProjectTests
{
protected:
    SystemTests() : SampleProjectTests(Arena) {}

    void AuthorLevel(Level::Level& level) override
    {
        AuthorGameplaySettings(level, AuthorPlayer(*Reflection::TypeRegistry::Find("ArenaPlayer")), "ArenaGameMode", "ArenaLevelBehavior");
        AuthorArena(level);
    }
};

TEST_F(SystemTests, ArenaDemoAuthorsBuildsAndRunsPackagedGame)
{
    AuthorBuildAndRun();
}
