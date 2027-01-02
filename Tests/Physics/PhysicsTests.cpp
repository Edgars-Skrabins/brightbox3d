#include "Common/TestUtilities.h"
#include "Level/Level.h"
#include "Physics/Collider.h"
#include "Physics/PhysicsTestTypes.h"
#include "Physics/PhysicsWorld.h"
#include "Physics/Rigidbody.h"
#include "Rendering/BuiltinAssets.h"

#include <gtest/gtest.h>

#include <vector>

using namespace DeimosForge;
using namespace DeimosForge::Physics;
using DeimosForge::Level::LevelObject;

namespace
{
    LevelObject* MakeGround(Level::Level& level)
    {
        LevelObject* ground = *level.CreateObject(LevelObject::StaticType());
        ground->SetName("Ground");
        ground->GetTransform().SetLocalPosition({ 0.0f, -0.5f, 0.0f });
        ground->AddComponent<Collider>()->SetSize({ 40.0f, 1.0f, 40.0f });
        return ground;
    }

    LevelObject* MakeBox(Level::Level& level, const Math::Vector3& position)
    {
        LevelObject* box = *level.CreateObject(LevelObject::StaticType());
        box->SetName("Box");
        box->GetTransform().SetLocalPosition(position);
        EXPECT_TRUE(Tests::Succeeded(box->AddComponent<Collider>()));
        EXPECT_TRUE(Tests::Succeeded(box->AddComponent<Rigidbody>()));
        return box;
    }

    void Simulate(Level::Level& level, float seconds)
    {
        int frames = static_cast<int>(seconds * 60.0f);
        for (int i = 0; i < frames; ++i)
        {
            level.Update(1.0f / 60.0f);
        }
    }

    void Step(Level::Level& level)
    {
        level.Update(level.GetFixedDeltaTime());
    }

    LevelObject* ObjectBelow(Level::Level& level, float x, TriggerQuery triggers = TriggerQuery::Ignore)
    {
        RaycastHit hit;
        return PhysicsWorld::Get(&level)->Raycast({ x, 50.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 100.0f, hit, triggers) ? hit.object : nullptr;
    }
}

TEST(PhysicsTests, BodiesFallAndRestOnStaticColliders)
{
    Level::Level level;
    MakeGround(level);
    LevelObject* box = MakeBox(level, { 0.0f, 5.0f, 0.0f });
    auto* recorder = *box->AddComponent<Tests::CollisionRecorder>();
    level.BeginPlay();
    ASSERT_NE(PhysicsWorld::Get(&level), nullptr);
    EXPECT_TRUE(PhysicsWorld::Get(&level)->IsRunning());
    Simulate(level, 0.5f);
    float midAir = box->GetTransform().GetPosition().y;
    EXPECT_LT(midAir, 5.0f);
    EXPECT_GT(midAir, 0.5f);
    Simulate(level, 3.0f);
    EXPECT_NEAR(box->GetTransform().GetPosition().y, 0.5f, 0.05f);
    EXPECT_GE(recorder->collisionEnter, 1);
    EXPECT_NEAR(box->GetComponent<Rigidbody>()->GetLinearVelocity().Length(), 0.0f, 0.1f);
    level.EndPlay();
    EXPECT_FALSE(PhysicsWorld::Get(&level)->IsRunning());
}

TEST(PhysicsTests, TriggersReportEnterAndExit)
{
    Level::Level level;
    LevelObject* zone = *level.CreateObject(LevelObject::StaticType());
    zone->GetTransform().SetLocalPosition({ 0.0f, 3.0f, 0.0f });
    auto* trigger = *zone->AddComponent<Collider>();
    trigger->SetSize({ 4.0f, 1.0f, 4.0f });
    trigger->SetTrigger(true);
    auto* zoneRecorder = *zone->AddComponent<Tests::CollisionRecorder>();
    LevelObject* ball = *level.CreateObject(LevelObject::StaticType());
    ball->GetTransform().SetLocalPosition({ 0.0f, 6.0f, 0.0f });
    auto* ballCollider = *ball->AddComponent<Collider>();
    ballCollider->SetShape(ColliderShape::Sphere);
    ballCollider->SetDiameter(0.5f);
    EXPECT_TRUE(Tests::Succeeded(ball->AddComponent<Rigidbody>()));
    level.BeginPlay();
    Simulate(level, 2.5f);
    EXPECT_GE(zoneRecorder->triggerEnter, 1);
    EXPECT_GE(zoneRecorder->triggerExit, 1);
    EXPECT_EQ(zoneRecorder->lastOther, ball);
    EXPECT_LT(ball->GetTransform().GetPosition().y, 0.0f);
    level.EndPlay();
}

TEST(PhysicsTests, RaycastsHitCollidersWithNormals)
{
    Level::Level level;
    LevelObject* ground = MakeGround(level);
    LevelObject* wall = *level.CreateObject(LevelObject::StaticType());
    wall->GetTransform().SetLocalPosition({ 0.0f, 1.0f, 5.0f });
    wall->AddComponent<Collider>()->SetSize({ 4.0f, 2.0f, 0.5f });
    level.BeginPlay();
    RaycastHit hit;
    ASSERT_TRUE(PhysicsWorld::Raycast(&level, { 0.0f, 10.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 100.0f, hit));
    EXPECT_EQ(hit.object, ground);
    EXPECT_NEAR(hit.distance, 10.0f, 0.01f);
    EXPECT_NEAR(hit.normal.y, 1.0f, 0.01f);
    ASSERT_TRUE(PhysicsWorld::Raycast(&level, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 100.0f, hit));
    EXPECT_EQ(hit.object, wall);
    EXPECT_NEAR(hit.point.z, 4.75f, 0.01f);
    EXPECT_NEAR(hit.normal.z, -1.0f, 0.01f);
    EXPECT_FALSE(PhysicsWorld::Raycast(&level, { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 100.0f, hit));
    level.EndPlay();
}

TEST(PhysicsTests, VelocityApiAndRuntimeChanges)
{
    Level::Level level;
    PhysicsWorld::Get(&level)->SetGravity({ 0.0f, 0.0f, 0.0f });
    LevelObject* box = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    level.BeginPlay();
    level.Update(1.0f / 60.0f);
    auto* body = box->GetComponent<Rigidbody>();
    body->SetLinearVelocity({ 2.0f, 0.0f, 0.0f });
    Simulate(level, 1.0f);
    EXPECT_NEAR(box->GetTransform().GetPosition().x, 2.0f, 0.15f);
    box->GetTransform().SetPosition({ 10.0f, 0.0f, 0.0f });
    level.Update(1.0f / 60.0f);
    EXPECT_GT(box->GetTransform().GetPosition().x, 9.9f);

    LevelObject* spawned = MakeBox(level, { 0.0f, 3.0f, 0.0f });
    spawned->GetTransform().SetLocalScale({ 2.0f, 2.0f, 2.0f });
    level.Update(1.0f / 60.0f);
    RaycastHit hit;
    ASSERT_TRUE(PhysicsWorld::Raycast(&level, { 0.0f, 10.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 100.0f, hit));
    EXPECT_EQ(hit.object, spawned);
    EXPECT_NEAR(hit.point.y, 4.0f, 0.05f);
    spawned->Destroy();
    level.Update(1.0f / 60.0f);
    EXPECT_FALSE(PhysicsWorld::Raycast(&level, { 0.0f, 10.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 100.0f, hit));
    level.EndPlay();
}

TEST(PhysicsTests, CollisionCallbacksMayAddComponents)
{
    Level::Level level;
    MakeGround(level);
    LevelObject* box = MakeBox(level, { 0.0f, 0.6f, 0.0f });
    ASSERT_TRUE(Tests::Succeeded(box->AddComponent<Tests::AddsComponentsOnCollision>()));
    auto* recorder = *box->AddComponent<Tests::CollisionRecorder>();
    size_t initial = box->GetComponents().size();
    level.BeginPlay();
    Simulate(level, 0.5f);
    EXPECT_EQ(recorder->collisionEnter, 1);
    ASSERT_EQ(box->GetComponents().size(), initial + Tests::AddsComponentsOnCollision::AddedCount);
    EXPECT_EQ(static_cast<Tests::CollisionRecorder*>(box->GetComponents().back().get())->collisionEnter, 0);
    level.EndPlay();
}

TEST(PhysicsTests, InactiveObjectsAndDisabledCollidersDoNotCollide)
{
    Level::Level level;
    LevelObject* ground = MakeGround(level);
    Collider* collider = ground->GetComponent<Collider>();
    LevelObject* late = MakeBox(level, { 60.0f, 0.0f, 0.0f });
    late->GetComponent<Rigidbody>()->SetMotionType(MotionType::Static);
    late->SetActive(false);
    level.BeginPlay();
    EXPECT_EQ(ObjectBelow(level, 0.0f), ground);
    EXPECT_EQ(ObjectBelow(level, 60.0f), nullptr);

    ground->SetActive(false);
    late->SetActive(true);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 0.0f), nullptr);
    EXPECT_EQ(ObjectBelow(level, 60.0f), late);

    ground->SetActive(true);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 0.0f), ground);
    collider->SetEnabled(false);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 0.0f), nullptr);
    collider->SetEnabled(true);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 0.0f), ground);
    level.EndPlay();
}

TEST(PhysicsTests, ColliderSettersChangeTheRunningBody)
{
    Level::Level level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    Collider* collider = *object->AddComponent<Collider>();
    level.BeginPlay();
    EXPECT_EQ(ObjectBelow(level, 3.0f), nullptr);

    collider->SetSize({ 8.0f, 1.0f, 1.0f });
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 3.0f), object);
    collider->SetCenter({ 10.0f, 0.0f, 0.0f });
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 3.0f), nullptr);
    EXPECT_EQ(ObjectBelow(level, 13.0f), object);
    collider->SetTrigger(true);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 13.0f), nullptr);
    collider->SetTrigger(false);
    collider->SetCenter({ 0.0f, 0.0f, 0.0f });
    collider->SetShape(ColliderShape::Sphere);
    collider->SetDiameter(2.0f);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 0.9f), object);
    EXPECT_EQ(ObjectBelow(level, 1.1f), nullptr);
    collider->SetShape(ColliderShape::Mesh);
    collider->SetMesh(Assets::AssetReference<Geometry::ModelAsset>(Rendering::BuiltinAssets::Cube()), 0);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 0.4f), object);
    EXPECT_EQ(ObjectBelow(level, 0.9f), nullptr);
    level.EndPlay();
}

TEST(PhysicsTests, MotionSetRightAfterSpawningIsKept)
{
    Level::Level level;
    PhysicsWorld::Get(&level)->SetGravity({ 0.0f, 0.0f, 0.0f });
    level.BeginPlay();
    Rigidbody* thrown = MakeBox(level, { 0.0f, 0.0f, 0.0f })->GetComponent<Rigidbody>();
    thrown->SetLinearVelocity({ 3.0f, 0.0f, 0.0f });
    EXPECT_NEAR(thrown->GetLinearVelocity().x, 3.0f, 0.01f);
    Rigidbody* kicked = MakeBox(level, { 0.0f, 10.0f, 0.0f })->GetComponent<Rigidbody>();
    kicked->AddImpulse({ 3.0f, 0.0f, 0.0f });
    Rigidbody* pushed = MakeBox(level, { 0.0f, 20.0f, 0.0f })->GetComponent<Rigidbody>();
    pushed->AddForce({ 180.0f, 0.0f, 0.0f });
    pushed->SetFreezeRotation(true);
    Step(level);
    EXPECT_NEAR(thrown->GetLinearVelocity().x, 3.0f, 0.1f);
    EXPECT_NEAR(kicked->GetLinearVelocity().x, 3.0f, 0.1f);
    EXPECT_NEAR(pushed->GetLinearVelocity().x, 3.0f, 0.1f);
    level.EndPlay();
}

TEST(PhysicsTests, ChangingABodyKeepsItsVelocity)
{
    Level::Level level;
    PhysicsWorld::Get(&level)->SetGravity({ 0.0f, 0.0f, 0.0f });
    LevelObject* box = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    Collider* extra = *box->AddComponent<Collider>();
    Rigidbody* body = box->GetComponent<Rigidbody>();
    level.BeginPlay();
    body->SetLinearVelocity({ 3.0f, 0.0f, 0.0f });
    body->SetAngularVelocity({ 0.0f, 2.0f, 0.0f });
    body->SetMass(5.0f);
    Step(level);
    box->GetTransform().SetLocalScale({ 2.0f, 2.0f, 2.0f });
    Step(level);
    box->RemoveComponent(extra);
    Step(level);
    Step(level);
    EXPECT_NEAR(body->GetLinearVelocity().x, 3.0f, 0.1f);
    EXPECT_NEAR(body->GetAngularVelocity().y, 2.0f, 0.1f);
    level.EndPlay();
}

TEST(PhysicsTests, DestroyedAndDisabledObjectsReportExit)
{
    Level::Level level;
    MakeGround(level);
    LevelObject* box = MakeBox(level, { 0.0f, 0.5f, 0.0f });
    LevelObject* survivor = MakeBox(level, { 0.0f, 1.5f, 0.0f });
    auto* recorder = *survivor->AddComponent<Tests::CollisionRecorder>();
    level.BeginPlay();
    Simulate(level, 0.2f);
    ASSERT_EQ(recorder->collisionEnter, 1);
    survivor->GetComponent<Rigidbody>()->SetMass(3.0f);
    Simulate(level, 0.2f);
    EXPECT_EQ(recorder->collisionEnter, 1);
    EXPECT_EQ(recorder->collisionExit, 0);

    box->SetActive(false);
    Step(level);
    EXPECT_EQ(recorder->collisionExit, 1);
    box->SetActive(true);
    Step(level);
    Step(level);
    EXPECT_EQ(recorder->collisionEnter, 2);
    box->Destroy();
    Step(level);
    EXPECT_EQ(recorder->collisionExit, 2);
    EXPECT_EQ(recorder->lastExited, box);
    level.EndPlay();
}

TEST(PhysicsTests, ObjectsDestroyedInAContactCallbackAreNotReportedAgain)
{
    Level::Level level;
    Core::Guid ground = MakeGround(level)->GetId();
    LevelObject* box = MakeBox(level, { 0.0f, 0.5f, 0.0f });
    ASSERT_TRUE(Tests::Succeeded(box->AddComponent<Tests::DestroysOtherOnCollision>()));
    auto* recorder = *box->AddComponent<Tests::CollisionRecorder>();
    level.BeginPlay();
    Simulate(level, 0.2f);
    EXPECT_EQ(level.FindObject(ground), nullptr);
    EXPECT_EQ(recorder->collisionEnter, 0);
    level.EndPlay();
}

TEST(PhysicsTests, ChildCollidersJoinTheParentBody)
{
    Level::Level level;
    MakeGround(level);
    LevelObject* parent = MakeBox(level, { 0.0f, 5.0f, 0.0f });
    parent->GetComponent<Rigidbody>()->SetFreezeRotation(true);
    LevelObject* child = *level.CreateObject(LevelObject::StaticType());
    child->SetParent(parent);
    child->GetTransform().SetLocalPosition({ 0.0f, -2.0f, 0.0f });
    ASSERT_TRUE(Tests::Succeeded(child->AddComponent<Collider>()));
    level.BeginPlay();
    Simulate(level, 3.0f);
    EXPECT_NEAR(parent->GetTransform().GetPosition().y, 2.5f, 0.05f);
    EXPECT_NEAR(child->GetTransform().GetPosition().y, 0.5f, 0.05f);

    child->GetTransform().SetLocalPosition({ 0.0f, -1.0f, 0.0f });
    Simulate(level, 2.0f);
    EXPECT_NEAR(parent->GetTransform().GetPosition().y, 1.5f, 0.05f);

    child->SetParent(nullptr);
    child->GetTransform().SetPosition({ 10.0f, 0.5f, 0.0f });
    Simulate(level, 2.0f);
    EXPECT_NEAR(parent->GetTransform().GetPosition().y, 0.5f, 0.05f);
    EXPECT_EQ(ObjectBelow(level, 10.0f), child);

    child->SetParent(parent);
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 10.0f), parent);
    child->Destroy();
    Step(level);
    Step(level);
    EXPECT_NE(ObjectBelow(level, 10.0f), parent);
    level.EndPlay();
}

TEST(PhysicsTests, NestedBodiesMoveOnce)
{
    Level::Level level;
    PhysicsWorld::Get(&level)->SetGravity({ 0.0f, 0.0f, 0.0f });
    std::vector<LevelObject*> chain;
    for (int i = 0; i < 6; ++i)
    {
        LevelObject* box = MakeBox(level, { 0.0f, 3.0f * static_cast<float>(i), 0.0f });
        if (!chain.empty())
        {
            box->SetParent(chain.back());
        }
        chain.push_back(box);
    }
    level.BeginPlay();
    for (LevelObject* box : chain)
    {
        box->GetComponent<Rigidbody>()->SetLinearVelocity({ 1.0f, 0.0f, 0.0f });
    }
    Simulate(level, 1.0f);
    for (LevelObject* box : chain)
    {
        EXPECT_NEAR(box->GetTransform().GetPosition().x, chain.front()->GetTransform().GetPosition().x, 0.01f);
    }
    level.EndPlay();
}

TEST(PhysicsTests, EveryColliderKeepsItsOwnMaterial)
{
    Level::Level level;
    LevelObject* ground = MakeGround(level);
    ground->GetComponent<Collider>()->SetCenter({ 0.0f, 0.0f, 20.0f });
    Collider* bouncy = *ground->AddComponent<Collider>();
    bouncy->SetSize({ 40.0f, 1.0f, 40.0f });
    bouncy->SetCenter({ 0.0f, 0.0f, -20.0f });
    Collider::StaticType().FindProperty("m_restitution")->GetValue<float>(ground->GetComponent<Collider>()) = 0.0f;
    Collider::StaticType().FindProperty("m_restitution")->GetValue<float>(bouncy) = 1.0f;
    LevelObject* dull = MakeBox(level, { 0.0f, 3.0f, 10.0f });
    LevelObject* bouncing = MakeBox(level, { 0.0f, 3.0f, -10.0f });
    level.BeginPlay();
    Simulate(level, 1.2f);
    EXPECT_NEAR(dull->GetTransform().GetPosition().y, 0.5f, 0.05f);
    EXPECT_GT(bouncing->GetTransform().GetPosition().y, 1.0f);
    level.EndPlay();
}

TEST(PhysicsTests, KinematicBodiesAndTriggersStayWhereTheyWereMoved)
{
    Level::Level level;
    LevelObject* platform = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    Rigidbody* body = platform->GetComponent<Rigidbody>();
    body->SetMotionType(MotionType::Kinematic);
    LevelObject* zone = *level.CreateObject(LevelObject::StaticType());
    ASSERT_TRUE(Tests::Succeeded(zone->AddComponent<Collider>()));
    zone->GetComponent<Collider>()->SetTrigger(true);
    level.BeginPlay();
    Step(level);

    platform->GetTransform().SetPosition({ 5.0f, 0.0f, 0.0f });
    zone->GetTransform().SetPosition({ -5.0f, 0.0f, 0.0f });
    Simulate(level, 0.5f);
    EXPECT_EQ(ObjectBelow(level, 5.0f), platform);
    EXPECT_EQ(ObjectBelow(level, -5.0f, TriggerQuery::Include), zone);
    body->MovePosition({ 8.0f, 0.0f, 0.0f });
    Simulate(level, 0.5f);
    EXPECT_NEAR(platform->GetTransform().GetPosition().x, 8.0f, 0.001f);
    EXPECT_EQ(ObjectBelow(level, 8.0f), platform);
    body->SetLinearVelocity({ 2.0f, 0.0f, 0.0f });
    Simulate(level, 0.5f);
    EXPECT_NEAR(platform->GetTransform().GetPosition().x, 9.0f, 0.1f);
    EXPECT_EQ(ObjectBelow(level, platform->GetTransform().GetPosition().x), platform);
    level.EndPlay();
}

TEST(PhysicsTests, AKinematicBodyRebuiltWhileMovingStopsAtItsTarget)
{
    Level::Level level;
    LevelObject* platform = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    platform->GetComponent<Rigidbody>()->SetMotionType(MotionType::Kinematic);
    ASSERT_TRUE(Tests::Succeeded(platform->AddComponent<Tests::ChangesMassEveryStep>()));
    level.BeginPlay();
    Step(level);
    platform->GetTransform().SetPosition({ 5.0f, 0.0f, 0.0f });
    Simulate(level, 0.5f);
    EXPECT_NEAR(platform->GetTransform().GetPosition().x, 5.0f, 0.001f);
    EXPECT_EQ(ObjectBelow(level, 5.0f), platform);
    level.EndPlay();
}

TEST(PhysicsTests, MovePositionDoesNotLaunchADynamicBody)
{
    Level::Level level;
    PhysicsWorld::Get(&level)->SetGravity({ 0.0f, 0.0f, 0.0f });
    LevelObject* box = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    level.BeginPlay();
    box->GetComponent<Rigidbody>()->MovePosition({ 8.0f, 0.0f, 0.0f });
    Simulate(level, 0.5f);
    EXPECT_NEAR(box->GetTransform().GetPosition().x, 8.0f, 0.01f);
    level.EndPlay();
}

TEST(PhysicsTests, SleepingBodiesStayInContactUntilTheirSupportIsGone)
{
    Level::Level level;
    LevelObject* ground = MakeGround(level);
    LevelObject* box = MakeBox(level, { 0.0f, 0.5f, 0.0f });
    Rigidbody* body = box->GetComponent<Rigidbody>();
    auto* recorder = *box->AddComponent<Tests::CollisionRecorder>();
    level.BeginPlay();
    Simulate(level, 3.0f);
    ASSERT_TRUE(body->IsSleeping());
    EXPECT_EQ(recorder->collisionEnter, 1);
    EXPECT_EQ(recorder->collisionExit, 0);
    body->WakeUp();
    Step(level);
    EXPECT_EQ(recorder->collisionEnter, 1);
    EXPECT_EQ(recorder->collisionExit, 0);

    Simulate(level, 3.0f);
    ASSERT_TRUE(body->IsSleeping());
    ground->GetComponent<Collider>()->SetEnabled(false);
    Simulate(level, 0.5f);
    EXPECT_LT(box->GetTransform().GetPosition().y, 0.0f);
    EXPECT_EQ(recorder->collisionExit, 1);
    level.EndPlay();
}

TEST(PhysicsTests, AChildColliderDoesNotChangeTheParentShape)
{
    Level::Level level;
    LevelObject* parent = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    parent->GetComponent<Rigidbody>()->SetMotionType(MotionType::Static);
    parent->GetTransform().SetLocalScale({ 10.0f, 1.0f, 10.0f });
    LevelObject* child = *level.CreateObject(LevelObject::StaticType());
    child->SetParent(parent);
    child->GetTransform().SetLocalPosition({ 0.0f, -20.0f, 0.0f });
    Collider* collider = *child->AddComponent<Collider>();
    collider->SetShape(ColliderShape::Sphere);
    level.BeginPlay();
    RaycastHit hit;
    ASSERT_TRUE(PhysicsWorld::Raycast(&level, { 4.5f, 10.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 15.0f, hit));
    EXPECT_NEAR(hit.point.y, 0.5f, 0.01f);
    level.EndPlay();
}

TEST(PhysicsTests, ChildCollidersFollowTheScaleAndMirroringOfTheirParent)
{
    Level::Level level;
    LevelObject* parent = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    parent->GetComponent<Rigidbody>()->SetMotionType(MotionType::Static);
    parent->GetTransform().SetLocalScale({ 2.0f, 1.0f, 1.0f });
    LevelObject* child = *level.CreateObject(LevelObject::StaticType());
    child->SetParent(parent);
    child->GetTransform().SetLocalPosition({ 5.0f, 0.0f, 0.0f });
    ASSERT_TRUE(Tests::Succeeded(child->AddComponent<Collider>()));
    level.BeginPlay();
    EXPECT_EQ(ObjectBelow(level, 10.0f), parent);
    EXPECT_EQ(ObjectBelow(level, -10.0f), nullptr);
    parent->GetTransform().SetLocalScale({ -2.0f, 1.0f, 1.0f });
    Step(level);
    EXPECT_EQ(ObjectBelow(level, 10.0f), nullptr);
    EXPECT_EQ(ObjectBelow(level, -10.0f), parent);
    level.EndPlay();
}

TEST(PhysicsTests, ASleepingBodyFallsWhenTheBodyBelowIsMovedAway)
{
    Level::Level level;
    MakeGround(level);
    LevelObject* lower = MakeBox(level, { 0.0f, 0.5f, 0.0f });
    LevelObject* upper = MakeBox(level, { 0.0f, 1.5f, 0.0f });
    level.BeginPlay();
    Simulate(level, 3.0f);
    ASSERT_TRUE(upper->GetComponent<Rigidbody>()->IsSleeping());
    lower->GetComponent<Rigidbody>()->MovePosition({ 10.0f, 0.5f, 0.0f });
    Simulate(level, 2.0f);
    EXPECT_NEAR(upper->GetTransform().GetPosition().y, 0.5f, 0.05f);
    level.EndPlay();
}

TEST(PhysicsTests, HittingASleepingBodyDoesNotEndItsOtherContacts)
{
    Level::Level level;
    LevelObject* ground = MakeGround(level);
    LevelObject* box = MakeBox(level, { 0.0f, 0.5f, 0.0f });
    box->GetComponent<Rigidbody>()->SetMass(1000.0f);
    auto* recorder = *ground->AddComponent<Tests::CollisionRecorder>();
    LevelObject* bullet = MakeBox(level, { -20.0f, 0.6f, 0.0f });
    bullet->GetComponent<Rigidbody>()->SetGravityScale(0.0f);
    Rigidbody::StaticType().FindProperty("m_continuousCollision")->GetValue<bool>(bullet->GetComponent<Rigidbody>()) = true;
    level.BeginPlay();
    Simulate(level, 3.0f);
    ASSERT_TRUE(box->GetComponent<Rigidbody>()->IsSleeping());
    bullet->GetComponent<Rigidbody>()->SetLinearVelocity({ 200.0f, 0.0f, 0.0f });
    int steps = 0;
    while (box->GetComponent<Rigidbody>()->IsSleeping() && steps < 60)
    {
        Step(level);
        ++steps;
    }
    ASSERT_LT(steps, 60);
    EXPECT_EQ(recorder->collisionExit, 0);
    level.EndPlay();
}

TEST(PhysicsTests, RaycastsSeeChangesFromTheSameFrame)
{
    Level::Level level;
    LevelObject* ground = MakeGround(level);
    level.BeginPlay();
    ground->SetActive(false);
    EXPECT_EQ(ObjectBelow(level, 0.0f), nullptr);
    ground->SetActive(true);
    EXPECT_EQ(ObjectBelow(level, 0.0f), ground);
    level.EndPlay();
}

TEST(PhysicsTests, MovingABodyDuringTheFixedUpdateIsKept)
{
    Level::Level level;
    LevelObject* box = MakeBox(level, { 0.0f, 0.0f, 0.0f });
    ASSERT_TRUE(Tests::Succeeded(box->AddComponent<Tests::TeleportsOnce>()));
    level.BeginPlay();
    Step(level);
    Step(level);
    EXPECT_NEAR(box->GetTransform().GetPosition().x, Tests::TeleportsOnce::Distance, 0.01f);
    level.EndPlay();
}

TEST(PhysicsTests, ABodyWithOnlyTriggersFallsThroughSolids)
{
    Level::Level level;
    MakeGround(level);
    LevelObject* pickup = MakeBox(level, { 0.0f, 3.0f, 0.0f });
    pickup->GetComponent<Collider>()->SetTrigger(true);
    auto* recorder = *pickup->AddComponent<Tests::CollisionRecorder>();
    level.BeginPlay();
    Simulate(level, 0.25f);
    EXPECT_LT(pickup->GetTransform().GetPosition().y, 2.9f);
    Simulate(level, 2.0f);
    EXPECT_LT(pickup->GetTransform().GetPosition().y, -2.0f);
    EXPECT_EQ(recorder->collisionEnter, 0);
    EXPECT_EQ(recorder->triggerEnter, 1);
    EXPECT_EQ(recorder->triggerExit, 1);
    level.EndPlay();
}
