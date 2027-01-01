#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Level/Level.h"
#include "Physics/Collider.h"
#include "Physics/PhysicsWorld.h"
#include "Physics/Rigidbody.h"
#include "Rendering/Tilemap.h"
#include "Serialization/ObjectSerializer.h"
#include "TileBrush.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using namespace DeimosForge::Physics;
using DeimosForge::Level::LevelObject;

namespace
{
    LevelObject* AddBody(Level::Level& level, const Math::Vector3& position, MotionPlane plane)
    {
        LevelObject* object = *level.CreateObject(LevelObject::StaticType());
        object->GetTransform().SetLocalPosition(position);
        EXPECT_TRUE(Tests::Succeeded(object->AddComponent<Collider>()));
        object->AddComponent<Rigidbody>()->SetMotionPlane(plane);
        return object;
    }

    void Simulate(Level::Level& level, float seconds)
    {
        for (int frame = 0; frame < static_cast<int>(seconds * 60.0f); ++frame)
        {
            level.Update(1.0f / 60.0f);
        }
    }

    class TilePhysicsTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_root = Tests::MakeTempDirectory("TilePhysics");
            std::filesystem::create_directories(m_root / "Assets");
            Assets::AssetDatabase::Get().Open(m_root);
            Rendering::TileSet tileSet;
            tileSet.ToggleSolid(1);
            Serialization::JsonDocument document;
            Serialization::SerializeProperties(tileSet, document, document.GetAllocator());
            LevelObject* object = *m_level.CreateObject(LevelObject::StaticType());
            m_tilemap = *object->AddComponent<Rendering::Tilemap>();
            Assets::AssetReference<Rendering::TileSet> reference;
            reference.guid = Assets::AssetDatabase::Get().CreateJsonAsset("Tiles.tileset", document);
            m_tilemap->SetTileSet(reference);
            object->AddComponent<Collider>()->SetShape(ColliderShape::Tilemap);
        }

        void TearDown() override
        {
            Assets::AssetDatabase::Get().Close();
            std::error_code ignored;
            std::filesystem::remove_all(m_root, ignored);
        }

        std::filesystem::path m_root;
        Level::Level m_level;
        Rendering::Tilemap* m_tilemap = nullptr;
    };
}

TEST(PlanarPhysicsTests, PlanarBodiesNeverLeaveThePlane)
{
    Level::Level level;
    LevelObject* planar = AddBody(level, { 0.0f, 0.0f, 0.0f }, MotionPlane::XY);
    LevelObject* free = AddBody(level, { 10.0f, 0.0f, 0.0f }, MotionPlane::Free);
    level.BeginPlay();
    for (LevelObject* object : { planar, free })
    {
        Rigidbody* body = object->GetComponent<Rigidbody>();
        body->SetLinearVelocity({ 1.0f, 0.0f, 3.0f });
        body->SetAngularVelocity({ 2.0f, 2.0f, 2.0f });
    }
    Simulate(level, 1.0f);
    EXPECT_NEAR(planar->GetTransform().GetPosition().z, 0.0f, 1e-3f);
    EXPECT_GT(planar->GetTransform().GetPosition().x, 0.5f);
    EXPECT_NEAR(planar->GetTransform().GetForward().z, 1.0f, 1e-3f);
    EXPECT_GT(free->GetTransform().GetPosition().z, 1.0f);
}

TEST(PlanarPhysicsTests, FreezeRotationCombinesWithThePlane)
{
    Level::Level level;
    LevelObject* object = AddBody(level, {}, MotionPlane::XY);
    object->GetComponent<Rigidbody>()->SetFreezeRotation(true);
    level.BeginPlay();
    object->GetComponent<Rigidbody>()->SetAngularVelocity({ 0.0f, 0.0f, 5.0f });
    Simulate(level, 0.5f);
    EXPECT_NEAR(object->GetTransform().GetRight().x, 1.0f, 1e-3f);
    EXPECT_LT(object->GetTransform().GetPosition().y, -0.5f);
}

TEST_F(TilePhysicsTests, BodiesLandOnSolidTilesAndFallThroughOthers)
{
    Editor::TileBrush::Apply(*m_tilemap, Editor::TileBrush::Rectangle({ -5, -1 }, { 4, -1 }), 1);
    Editor::TileBrush::Apply(*m_tilemap, Editor::TileBrush::Rectangle({ 5, -1 }, { 14, -1 }), 0);
    LevelObject* landing = AddBody(m_level, { 0.0f, 3.0f, 0.0f }, MotionPlane::XY);
    LevelObject* falling = AddBody(m_level, { 10.0f, 3.0f, 0.0f }, MotionPlane::XY);
    m_level.BeginPlay();
    Simulate(m_level, 2.0f);
    EXPECT_NEAR(landing->GetTransform().GetPosition().y, 0.5f, 0.05f);
    EXPECT_LT(falling->GetTransform().GetPosition().y, -3.0f);
}

TEST_F(TilePhysicsTests, CollisionFollowsTilesChangedDuringPlay)
{
    Editor::TileBrush::Apply(*m_tilemap, Editor::TileBrush::Rectangle({ -3, -1 }, { 3, -1 }), 1);
    LevelObject* body = AddBody(m_level, { 0.0f, 1.0f, 0.0f }, MotionPlane::XY);
    body->GetComponent<Rigidbody>()->SetFreezeRotation(true);
    m_level.BeginPlay();
    Simulate(m_level, 1.0f);
    EXPECT_NEAR(body->GetTransform().GetPosition().y, 0.5f, 0.05f);
    m_tilemap->Clear();
    body->GetComponent<Rigidbody>()->SetLinearVelocity({ 0.0f, -0.1f, 0.0f });
    Simulate(m_level, 1.0f);
    EXPECT_LT(body->GetTransform().GetPosition().y, -1.0f);
}

TEST_F(TilePhysicsTests, CollidingBodiesStayInThePlaneForAThousandSteps)
{
    constexpr float ThousandSteps = 1000.0f / 60.0f;
    Editor::TileBrush::Apply(*m_tilemap, Editor::TileBrush::Rectangle({ -8, -1 }, { 8, -1 }), 1);
    std::vector<LevelObject*> bodies;
    for (int index = 0; index < 12; ++index)
    {
        bodies.push_back(AddBody(m_level, { static_cast<float>(index % 3) * 0.7f, 1.0f + static_cast<float>(index), 0.25f }, MotionPlane::XY));
    }
    m_level.BeginPlay();
    Simulate(m_level, ThousandSteps);
    for (const LevelObject* body : bodies)
    {
        EXPECT_NEAR(body->GetTransform().GetPosition().z, 0.25f, 1e-3f);
        EXPECT_NEAR(body->GetTransform().GetForward().z, 1.0f, 1e-3f);
    }
}
