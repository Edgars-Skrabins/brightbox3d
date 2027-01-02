#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Profiler.h"
#include "Level/Level.h"
#include "Level/LevelAssets.h"
#include "Level/LevelSerializer.h"
#include "Level/LevelTestTypes.h"
#include "Level/MissingComponent.h"
#include "Level/ObjectReplacer.h"
#include "Level/UnloadedTypes.h"
#include "Serialization/ObjectSerializer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

using namespace DeimosForge;
using DeimosForge::Level::LevelObject;
using DeimosForge::Level::LevelCollection;
using DeimosForge::Level::LevelSerializer;
using DeimosForge::Level::LevelObjectLibrary;
using DeimosForge::Level::LevelCollectionAsset;
using DeimosForge::Level::MissingComponent;

using namespace DeimosForge::Tests;
using RuntimeLevel = DeimosForge::Level::Level;

namespace DeimosForge::Tests
{
    std::vector<std::string>& LifecycleLog()
    {
        static std::vector<std::string> log;
        return log;
    }

    void CreatesChildOnDestroy::OnDestroy()
    {
        LevelObject* child = *GetLevel()->CreateObject(LevelObject::StaticType(), nullptr, m_childParent ? m_childParent : GetOwner());
        EXPECT_TRUE(child->AddComponent<RecordingComponent>());
    }

    void RespawnsItselfOnDestroy::OnDestroy()
    {
        LevelObject* child = *GetLevel()->CreateObject(LevelObject::StaticType(), nullptr, GetOwner());
        EXPECT_TRUE(child->AddComponent<RespawnsItselfOnDestroy>());
    }

    void CreatesRootOnDestroy::OnDestroy()
    {
        LevelObject* root = *GetLevel()->CreateObject(LevelObject::StaticType(), GetOwner()->GetCollection());
        EXPECT_TRUE(root->AddComponent<RecordingComponent>());
        if (m_isRepeating)
        {
            (*root->AddComponent<CreatesRootOnDestroy>())->m_isRepeating = true;
        }
    }

    void CreatesObjectsAtGameEnd::OnGameEnd()
    {
        for (int i = 0; i < CreatedCount; ++i)
        {
            EXPECT_NE(GetLevel()->CreateEngineObject<TestRules>(), nullptr);
        }
    }
}

namespace
{
    bool Contains(const std::vector<std::string>& log, const std::string& entry)
    {
        return std::find(log.begin(), log.end(), entry) != log.end();
    }

    int IndexOf(const std::vector<std::string>& log, const std::string& entry)
    {
        auto it = std::find(log.begin(), log.end(), entry);
        return it == log.end() ? -1 : static_cast<int>(it - log.begin());
    }

    void ExpectNear(const Math::Vector3& a, const Math::Vector3& b)
    {
        EXPECT_NEAR(a.x, b.x, 1.0e-4f);
        EXPECT_NEAR(a.y, b.y, 1.0e-4f);
        EXPECT_NEAR(a.z, b.z, 1.0e-4f);
    }

    class TempProject
    {
    public:
        TempProject()
        {
            m_root = Tests::MakeTempDirectory("Project");
            std::filesystem::create_directories(m_root / "Assets");
            Assets::AssetDatabase::Get().Open(m_root);
        }

        ~TempProject()
        {
            Assets::AssetDatabase::Get().Close();
            LevelObjectLibrary::Get().Clear();
            std::error_code error;
            std::filesystem::remove_all(m_root, error);
        }

        const std::filesystem::path& Root() const { return m_root; }

    private:
        std::filesystem::path m_root;
    };
}

TEST(LevelTests, TransformPropertiesUseTheirDisplayNames)
{
    const Reflection::TypeInfo& type = Level::Transform::StaticType();
    EXPECT_EQ(type.FindProperty("m_localPosition")->displayName, "Position");
    EXPECT_EQ(type.FindProperty("m_localRotation")->displayName, "Rotation");
    EXPECT_EQ(type.FindProperty("m_localScale")->displayName, "Scale");
    EXPECT_EQ(TestPlayer::StaticType().FindProperty("m_lives")->displayName, "Lives");
}

TEST(LevelTests, ConstObjectsHandOutConstComponentsAndLinks)
{
    RuntimeLevel level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    auto* component = *object->AddComponent<RecordingComponent>();
    const LevelObject& view = *object;
    static_assert(std::is_same_v<decltype(view.GetComponent<Level::Transform>()), const Level::Transform*>);
    static_assert(std::is_same_v<decltype(view.GetComponent<RecordingComponent>()), const RecordingComponent*>);
    static_assert(std::is_same_v<decltype(view.GetComponents<RecordingComponent>()), std::vector<const RecordingComponent*>>);
    static_assert(std::is_same_v<decltype(view.GetLinkRoot()), const LevelObject*>);
    EXPECT_EQ(view.GetComponent<Level::Transform>(), &object->GetTransform());
    EXPECT_EQ(view.GetComponent<RecordingComponent>(), component);
    EXPECT_EQ(view.FindComponentByLocalId(component->GetLocalId()), component);
    EXPECT_EQ(view.GetLinkRoot(), nullptr);
}

TEST(LevelTests, CreatingWrongTypesReturnsTypedErrors)
{
    RuntimeLevel level;
    Core::Result<LevelObject*> notAnObject = level.CreateObject(RecordingComponent::StaticType());
    ASSERT_FALSE(notAnObject);
    EXPECT_EQ(notAnObject.GetError().GetId(), Core::EngineText::NotLevelObjectType);
    EXPECT_EQ(notAnObject.GetError().GetArguments().front(), RecordingComponent::StaticType().GetName());

    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    Core::Result<DeimosForge::Level::LevelObjectComponent*> transform = object->AddComponent(DeimosForge::Level::Transform::StaticType());
    ASSERT_FALSE(transform);
    EXPECT_EQ(transform.GetError().GetId(), Core::EngineText::NotAComponent);
    EXPECT_EQ(object->GetComponents().size(), 0u);
}

TEST(LevelTests, TransformHierarchyComposesAndKeepsWorld)
{
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(LevelObject::StaticType());
    LevelObject* child = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
    parent->GetTransform().SetLocalPosition({ 10.0f, 0.0f, 0.0f });
    parent->GetTransform().SetLocalEulerAngles({ 0.0f, 90.0f, 0.0f });
    child->GetTransform().SetLocalPosition({ 0.0f, 0.0f, 1.0f });
    ExpectNear(child->GetTransform().GetPosition(), { 11.0f, 0.0f, 0.0f });
    ExpectNear(child->GetTransform().GetForward(), { 1.0f, 0.0f, 0.0f });

    child->SetParent(nullptr, Level::ParentTransform::KeepWorld);
    ExpectNear(child->GetTransform().GetPosition(), { 11.0f, 0.0f, 0.0f });
    ExpectNear(child->GetTransform().GetLocalPosition(), { 11.0f, 0.0f, 0.0f });
    EXPECT_EQ(level.GetDefaultCollection()->GetRoots().size(), 2u);

    child->SetParent(parent, Level::ParentTransform::KeepLocal);
    ExpectNear(child->GetTransform().GetPosition(), { 10.0f, 0.0f, -11.0f });
    EXPECT_TRUE(child->IsDescendantOf(parent));
    parent->SetParent(child);
    EXPECT_EQ(parent->GetParent(), nullptr);
}

TEST(LevelTests, LifecycleRunsInOrder)
{
    LifecycleLog().clear();
    RuntimeLevel level;
    auto* player = static_cast<TestPlayer*>(*level.CreateObject(TestPlayer::StaticType()));
    auto* component = *player->AddComponent<RecordingComponent>();
    EXPECT_TRUE(Contains(LifecycleLog(), "component:Initialize"));
    EXPECT_FALSE(Contains(LifecycleLog(), "component:Load"));

    level.BeginPlay();
    EXPECT_TRUE(Contains(LifecycleLog(), "Player:Load"));
    EXPECT_TRUE(Contains(LifecycleLog(), "component:Load"));
    EXPECT_TRUE(Contains(LifecycleLog(), "component:Enable"));
    EXPECT_FALSE(Contains(LifecycleLog(), "component:Start"));
    EXPECT_LT(IndexOf(LifecycleLog(), "component:Load"), IndexOf(LifecycleLog(), "component:Enable"));

    for (int i = 0; i < 60; ++i)
    {
        level.Update(1.0f / 60.0f);
    }
    EXPECT_TRUE(Contains(LifecycleLog(), "Player:Start"));
    EXPECT_TRUE(Contains(LifecycleLog(), "component:Start"));
    EXPECT_EQ(component->m_updates, 60);
    EXPECT_EQ(component->m_lateUpdates, 60);
    EXPECT_GE(component->m_fixedUpdates, 59);
    EXPECT_LE(component->m_fixedUpdates, 61);
    EXPECT_NEAR(player->m_elapsed, 1.0f, 1.0e-3f);

    player->SetActive(false);
    EXPECT_TRUE(Contains(LifecycleLog(), "component:Disable"));
    int updates = component->m_updates;
    level.Update(1.0f / 60.0f);
    EXPECT_EQ(component->m_updates, updates);
    player->SetActive(true);
    level.Update(1.0f / 60.0f);
    EXPECT_EQ(component->m_updates, updates + 1);

    LifecycleLog().clear();
    level.EndPlay();
    EXPECT_EQ(IndexOf(LifecycleLog(), "component:Disable"), 0);
    EXPECT_TRUE(Contains(LifecycleLog(), "Player:End"));
    EXPECT_TRUE(Contains(LifecycleLog(), "component:End"));
    EXPECT_LT(IndexOf(LifecycleLog(), "component:End"), IndexOf(LifecycleLog(), "component:Destroy"));
    EXPECT_LT(IndexOf(LifecycleLog(), "Player:End"), IndexOf(LifecycleLog(), "Player:Destroy"));
}

TEST(LevelTests, DestroyIsDeferredDuringPlay)
{
    LifecycleLog().clear();
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(LevelObject::StaticType());
    LevelObject* child = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
    child->AddComponent<RecordingComponent>()->m_label = "child";
    level.BeginPlay();
    level.Update(0.016f);

    Core::Guid childId = child->GetId();
    parent->Destroy();
    EXPECT_TRUE(child->IsPendingDestroy());
    EXPECT_NE(level.FindObject(childId), nullptr);
    level.Update(0.016f);
    EXPECT_EQ(level.FindObject(childId), nullptr);
    EXPECT_EQ(level.GetObjectCount(), 0u);
    EXPECT_TRUE(Contains(LifecycleLog(), "child:Disable"));
    EXPECT_TRUE(Contains(LifecycleLog(), "child:Destroy"));
    EXPECT_FALSE(Contains(LifecycleLog(), "child:End"));
    level.EndPlay();
}

TEST(LevelTests, ChildrenDetachedFromADestroyedParentAreStillDestroyed)
{
    LifecycleLog().clear();
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(LevelObject::StaticType());
    LevelObject* survivor = *level.CreateObject(LevelObject::StaticType());
    LevelObject* detached = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
    LevelObject* adopted = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
    LevelObject* nested = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
    for (LevelObject* child : { detached, adopted, nested })
    {
        ASSERT_TRUE(Tests::Succeeded(child->AddComponent<RecordingComponent>()));
    }
    level.BeginPlay();
    level.Update(0.016f);

    parent->Destroy();
    detached->SetParent(nullptr);
    adopted->SetParent(survivor);
    nested->SetParent(detached);
    level.Update(0.016f);

    const std::vector<std::string>& log = LifecycleLog();
    ASSERT_EQ(level.GetObjectCount(), 1u);
    EXPECT_EQ(level.GetObjects().front().get(), survivor);
    EXPECT_TRUE(survivor->GetChildren().empty());
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Disable"), 3);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Destroy"), 3);
}

TEST(LevelTests, SpawnDuringPlayLoadsImmediatelyAndStartsNextFrame)
{
    LifecycleLog().clear();
    RuntimeLevel level;
    level.BeginPlay();
    LevelObject* spawned = *level.CreateObject(LevelObject::StaticType());
    spawned->AddComponent<RecordingComponent>()->m_label = "spawned";
    EXPECT_TRUE(Contains(LifecycleLog(), "component:Load"));
    EXPECT_FALSE(Contains(LifecycleLog(), "spawned:Start"));
    level.Update(0.016f);
    EXPECT_TRUE(Contains(LifecycleLog(), "spawned:Start"));
    level.EndPlay();
}

TEST(LevelTests, CollectionRoundTripPreservesEverything)
{
    RuntimeLevel level;
    LevelCollection* collection = level.GetDefaultCollection();
    auto* player = static_cast<TestPlayer*>(*level.CreateObject(TestPlayer::StaticType()));
    player->SetName("Hero");
    player->m_lives = 9;
    player->GetTransform().SetLocalPosition({ 1.0f, 2.0f, 3.0f });
    auto* component = *player->AddComponent<RecordingComponent>();
    component->m_power = 4.5f;
    component->SetEnabled(false);
    LevelObject* child = *level.CreateObject(LevelObject::StaticType(), nullptr, player);
    child->SetName("Weapon");
    child->SetActive(false);

    Serialization::JsonDocument document;
    LevelSerializer::WriteCollection(*collection, document, document.GetAllocator());
    std::string text = Serialization::WriteJson(document);
    EXPECT_NE(text.find("\"m_lives\": 9"), std::string::npos);

    RuntimeLevel loaded;
    LevelCollection* target = loaded.AddCollection("Copy");
    ASSERT_TRUE(LevelSerializer::ReadCollection(loaded, *target, document));
    EXPECT_EQ(target->GetName(), "Main");
    ASSERT_EQ(target->GetRoots().size(), 1u);
    auto* hero = Reflection::Cast<TestPlayer>(target->GetRoots()[0]);
    ASSERT_NE(hero, nullptr);
    EXPECT_EQ(hero->GetId(), player->GetId());
    EXPECT_EQ(hero->GetName(), "Hero");
    EXPECT_EQ(hero->m_lives, 9);
    ExpectNear(hero->GetTransform().GetPosition(), { 1.0f, 2.0f, 3.0f });
    auto* loadedComponent = hero->GetComponent<RecordingComponent>();
    ASSERT_NE(loadedComponent, nullptr);
    EXPECT_EQ(loadedComponent->m_power, 4.5f);
    EXPECT_FALSE(loadedComponent->IsEnabled());
    EXPECT_EQ(loadedComponent->GetLocalId(), component->GetLocalId());
    ASSERT_EQ(hero->GetChildren().size(), 1u);
    EXPECT_EQ(hero->GetChildren()[0]->GetName(), "Weapon");
    EXPECT_FALSE(hero->GetChildren()[0]->IsActiveSelf());
}

TEST(LevelTests, MissingTypesArePreserved)
{
    const char* json = R"({
        "name": "Main",
        "objects": [{
            "id": "0123456789abcdef0123456789abcdef",
            "name": "Ghost",
            "$type": "DeletedGameplayClass",
            "active": true,
            "properties": { "m_secret": 42 },
            "transform": { "m_localPosition": [1, 2, 3] },
            "components": [{ "id": "11111111111111111111111111111111", "$type": "DeletedComponent", "enabled": true, "properties": { "m_value": "kept" } }],
            "children": []
        }]
    })";
    Serialization::JsonDocument document;
    ASSERT_TRUE(Serialization::ParseJson(json, document));
    RuntimeLevel level;
    LevelCollection* collection = level.AddCollection("Main");
    LevelSerializer::ReadCollection(level, *collection, document);
    ASSERT_EQ(collection->GetRoots().size(), 1u);
    LevelObject* ghost = collection->GetRoots()[0];
    EXPECT_EQ(ghost->GetMissingTypeName(), "DeletedGameplayClass");
    ASSERT_EQ(ghost->GetComponents().size(), 1u);
    EXPECT_NE(Reflection::Cast<MissingComponent>(ghost->GetComponents()[0].get()), nullptr);

    Serialization::JsonDocument written;
    LevelSerializer::WriteCollection(*collection, written, written.GetAllocator());
    std::string text = Serialization::WriteJson(written);
    EXPECT_NE(text.find("DeletedGameplayClass"), std::string::npos);
    EXPECT_NE(text.find("\"m_secret\": 42"), std::string::npos);
    EXPECT_NE(text.find("DeletedComponent"), std::string::npos);
    EXPECT_NE(text.find("\"kept\""), std::string::npos);
}

TEST(LevelTests, LevelsSavedWithOldClassNamesLoad)
{
    const char* json = R"({
        "name": "Main",
        "objects": [{
            "id": "0123456789abcdef0123456789abcdef",
            "name": "Old",
            "$type": "LevelObjectInstance",
            "active": true,
            "transform": { "m_localPosition": [1, 2, 3] },
            "components": [],
            "children": []
        }]
    })";
    Serialization::JsonDocument document;
    ASSERT_TRUE(Serialization::ParseJson(json, document));
    RuntimeLevel level;
    LevelCollection* collection = level.AddCollection("Main");
    LevelSerializer::ReadCollection(level, *collection, document);
    ASSERT_EQ(collection->GetRoots().size(), 1u);
    LevelObject* loaded = collection->GetRoots()[0];
    EXPECT_TRUE(loaded->GetMissingTypeName().empty());
    EXPECT_EQ(&loaded->GetType(), &LevelObject::StaticType());
    EXPECT_FLOAT_EQ(loaded->GetTransform().GetLocalPosition().y, 2.0f);

    Serialization::JsonDocument written;
    LevelSerializer::WriteCollection(*collection, written, written.GetAllocator());
    std::string text = Serialization::WriteJson(written);
    EXPECT_EQ(text.find("LevelObjectInstance"), std::string::npos);
    EXPECT_NE(text.find("\"LevelObject\""), std::string::npos);
}

namespace
{
    void ReplaceTypes(RuntimeLevel& level, std::initializer_list<const Reflection::TypeInfo*> types)
    {
        std::vector<const Reflection::TypeInfo*> replaced(types);
        DeimosForge::Level::ReplacementBatch batch;
        DeimosForge::Level::ObjectReplacer::Extract(level, [&](const Reflection::TypeInfo& type) { return std::find(replaced.begin(), replaced.end(), &type) != replaced.end(); }, batch);
        DeimosForge::Level::ObjectReplacer::DestroyExtracted(batch);
        DeimosForge::Level::ObjectReplacer::Restore(batch);
    }
}

TEST(ReplacementTests, DestroyedObjectReplacedBeforeUpdateIsRemovedSafely)
{
    RuntimeLevel level;
    LevelObject* player = *level.CreateObject(TestPlayer::StaticType());
    Core::Guid id = player->GetId();
    level.BeginPlay();
    level.Update(0.016f);
    player->Destroy();
    ReplaceTypes(level, { &TestPlayer::StaticType() });
    LevelObject* replaced = level.FindObject(id);
    ASSERT_NE(replaced, nullptr);
    EXPECT_TRUE(replaced->IsPendingDestroy());
    level.Update(0.016f);
    EXPECT_EQ(level.FindObject(id), nullptr);
    level.EndPlay();
}

TEST(ReplacementTests, ReplacedObjectsKeepTheirUpdateOrder)
{
    RuntimeLevel level;
    std::vector<Core::Guid> before;
    LevelObject* parent = nullptr;
    for (const Reflection::TypeInfo* type : { &TestPlayer::StaticType(), &LevelObject::StaticType(), &TestPlayer::StaticType(), &LevelObject::StaticType() })
    {
        parent = *level.CreateObject(*type, nullptr, parent);
        before.push_back(parent->GetId());
    }
    ReplaceTypes(level, { &TestPlayer::StaticType() });
    std::vector<Core::Guid> after;
    for (const auto& object : level.GetObjects())
    {
        after.push_back(object->GetId());
    }
    EXPECT_EQ(after, before);
}

TEST(ReplacementTests, ReplacedSiblingsKeepTheirOrder)
{
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(LevelObject::StaticType());
    std::vector<Core::Guid> before;
    for (const Reflection::TypeInfo* type : { &TestPlayer::StaticType(), &LevelObject::StaticType(), &TestPlayer::StaticType(), &TestPlayer::StaticType() })
    {
        before.push_back((*level.CreateObject(*type, nullptr, parent))->GetId());
    }
    parent->GetChildren().back()->SetSiblingIndex(0);
    std::rotate(before.begin(), before.end() - 1, before.end());
    ReplaceTypes(level, { &TestPlayer::StaticType() });
    std::vector<Core::Guid> after;
    for (const LevelObject* child : parent->GetChildren())
    {
        after.push_back(child->GetId());
    }
    EXPECT_EQ(after, before);
}

TEST(ReplacementTests, ReplacedParentsKeepTheirReplacedAndOrdinaryChildren)
{
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(TestPlayer::StaticType());
    Core::Guid parentId = parent->GetId();
    Core::Guid replacedChild = (*level.CreateObject(TestPlayer::StaticType(), nullptr, parent))->GetId();
    Core::Guid ordinaryChild = (*level.CreateObject(LevelObject::StaticType(), nullptr, parent))->GetId();
    ReplaceTypes(level, { &TestPlayer::StaticType() });
    LevelObject* restored = level.FindObject(parentId);
    ASSERT_NE(restored, nullptr);
    ASSERT_EQ(restored->GetChildren().size(), 2u);
    EXPECT_EQ(restored->GetChildren()[0], level.FindObject(replacedChild));
    EXPECT_EQ(restored->GetChildren()[1], level.FindObject(ordinaryChild));
    EXPECT_EQ(level.FindObject(ordinaryChild)->GetParent(), restored);
}

TEST(ReplacementTests, MissingTypesReturnWithTheirData)
{
    RuntimeLevel level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    Core::Guid id = object->GetId();
    object->SetName("Hero");
    object->SetMissingType("TestPlayer", "{\"m_lives\": 9}");
    auto missing = std::make_unique<DeimosForge::Level::MissingComponent>();
    missing->SetMissing("RecordingComponent", "{\"m_label\": \"kept\", \"m_power\": 4.0}");
    RuntimeLevel::AttachComponent(*object, std::move(missing));
    LevelObject* unknown = *level.CreateObject(LevelObject::StaticType(), nullptr, object);
    Core::Guid unknownId = unknown->GetId();
    unknown->SetMissingType("StillGone", "{}");

    DeimosForge::Level::ReplacementBatch batch;
    DeimosForge::Level::ObjectReplacer::ExtractReturned(level, batch);
    DeimosForge::Level::ObjectReplacer::DestroyExtracted(batch);
    DeimosForge::Level::ObjectReplacer::Restore(batch);

    LevelObject* restored = level.FindObject(id);
    ASSERT_NE(restored, nullptr);
    ASSERT_EQ(&restored->GetType(), &TestPlayer::StaticType());
    EXPECT_TRUE(restored->GetMissingTypeName().empty());
    EXPECT_EQ(restored->GetName(), "Hero");
    EXPECT_EQ(static_cast<TestPlayer*>(restored)->m_lives, 9);
    ASSERT_NE(restored->GetComponent<RecordingComponent>(), nullptr);
    EXPECT_EQ(restored->GetComponent<RecordingComponent>()->m_label, "kept");
    EXPECT_FLOAT_EQ(restored->GetComponent<RecordingComponent>()->m_power, 4.0f);
    ASSERT_EQ(restored->GetChildren().size(), 1u);
    EXPECT_EQ(restored->GetChildren()[0]->GetId(), unknownId);
    EXPECT_EQ(restored->GetChildren()[0]->GetMissingTypeName(), "StillGone");
}

TEST(ReplacementTests, ReplacedSubsystemsKnowTheComponentsOfTheirLevel)
{
    using Registry = DeimosForge::Level::LevelSubsystemRegistry;
    Registry::Register<ComponentTracker>();
    RuntimeLevel level;
    LevelObject* player = *level.CreateObject(TestPlayer::StaticType());
    LevelObject* ordinary = *level.CreateObject(LevelObject::StaticType());
    Core::Guid id = player->GetId();
    ASSERT_TRUE(player->AddComponent<RecordingComponent>());
    RuntimeLevel::AttachComponent(*ordinary, std::make_unique<MissingComponent>());
    auto* tracker = level.GetSubsystem<ComponentTracker>();
    tracker->m_score = 5;
    tracker->m_target = player;
    size_t count = level.GetSubsystems().size();
    ReplaceTypes(level, { &ComponentTracker::StaticType(), &TestPlayer::StaticType(), &RecordingComponent::StaticType() });

    EXPECT_EQ(level.GetSubsystems().size(), count);
    tracker = level.GetSubsystem<ComponentTracker>();
    ASSERT_NE(tracker, nullptr);
    EXPECT_EQ(tracker->m_score, 5);
    EXPECT_EQ(tracker->m_target, level.FindObject(id));
    std::vector<DeimosForge::Level::LevelObjectComponent*> components = { level.FindObject(id)->GetComponents()[0].get(), ordinary->GetComponents()[0].get() };
    EXPECT_EQ(tracker->m_components, components);

    Registry::Unregister(ComponentTracker::StaticType());
    ReplaceTypes(level, { &ComponentTracker::StaticType() });
    EXPECT_EQ(level.GetSubsystem<ComponentTracker>(), nullptr);
}

TEST(ReplacementTests, CarriedTransformsLeadToTheReplacedObjects)
{
    RuntimeLevel level;
    auto* holder = level.CreateEngineObject<TransformHolder>();
    std::vector<Core::Guid> ids;
    for (int i = 0; i < 3; ++i)
    {
        LevelObject* player = *level.CreateObject(TestPlayer::StaticType());
        ids.push_back(player->GetId());
        holder->m_transforms.push_back(&player->GetTransform());
    }
    ReplaceTypes(level, { &TestPlayer::StaticType() });
    for (size_t i = 0; i < ids.size(); ++i)
    {
        EXPECT_EQ(holder->m_transforms[i], &level.FindObject(ids[i])->GetTransform());
    }
}

TEST(ReplacementTests, DestroyedComponentReplacedBeforeUpdateIsRemovedSafely)
{
    RuntimeLevel level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    RecordingComponent* component = *object->AddComponent<RecordingComponent>();
    level.BeginPlay();
    level.Update(0.016f);
    object->RemoveComponent(component);
    ReplaceTypes(level, { &RecordingComponent::StaticType() });
    level.Update(0.016f);
    EXPECT_EQ(object->GetComponent<RecordingComponent>(), nullptr);
    EXPECT_EQ(object->GetComponents().size(), 0u);
    level.EndPlay();
}

TEST(ReplacementTests, RuntimeStateStructsSurviveReplacementWhole)
{
    RuntimeLevel level;
    auto* player = static_cast<TestPlayer*>(*level.CreateObject(TestPlayer::StaticType()));
    player->SetName("Hero");
    player->SetOwnerId(Core::Guid::Generate());
    player->SetHideInLevelContents(true);
    player->SetLink({ Core::Guid::Generate(), Core::Guid::Generate(), true });
    player->GetTransform().SetLocalPosition({ 1.0f, 2.0f, 3.0f });
    player->m_lives = 7;
    RecordingComponent* component = *player->AddComponent<RecordingComponent>();
    component->SetEnabled(false);
    level.BeginPlay();
    level.Update(0.016f);

    DeimosForge::Level::LevelObjectRuntimeState objectBefore = RuntimeLevel::GetRuntimeState(*player);
    DeimosForge::Level::ComponentRuntimeState componentBefore = RuntimeLevel::GetRuntimeState(*component);
    DeimosForge::Level::ComponentRuntimeState transformBefore = RuntimeLevel::GetRuntimeState(player->GetTransform());
    Core::Guid id = player->GetId();
    ReplaceTypes(level, { &TestPlayer::StaticType(), &RecordingComponent::StaticType() });

    auto* replaced = static_cast<TestPlayer*>(level.FindObject(id));
    ASSERT_NE(replaced, nullptr);
    DeimosForge::Level::LevelObjectRuntimeState objectAfter = RuntimeLevel::GetRuntimeState(*replaced);
    EXPECT_EQ(objectAfter.object.id, objectBefore.object.id);
    EXPECT_EQ(objectAfter.object.name, objectBefore.object.name);
    EXPECT_EQ(objectAfter.object.isActive, objectBefore.object.isActive);
    EXPECT_EQ(objectAfter.object.link.asset, objectBefore.object.link.asset);
    EXPECT_EQ(objectAfter.object.link.sourceId, objectBefore.object.link.sourceId);
    EXPECT_EQ(objectAfter.object.link.isRoot, objectBefore.object.link.isRoot);
    EXPECT_EQ(objectAfter.object.ownerId, objectBefore.object.ownerId);
    EXPECT_EQ(objectAfter.object.hideInLevelContents, objectBefore.object.hideInLevelContents);
    EXPECT_EQ(objectAfter.engine.hasLoaded, objectBefore.engine.hasLoaded);
    EXPECT_EQ(objectAfter.engine.hasStarted, objectBefore.engine.hasStarted);
    EXPECT_EQ(objectAfter.engine.isEnabledState, objectBefore.engine.isEnabledState);
    EXPECT_EQ(replaced->m_lives, 7);
    EXPECT_FLOAT_EQ(replaced->GetTransform().GetLocalPosition().z, 3.0f);
    EXPECT_EQ(RuntimeLevel::GetRuntimeState(replaced->GetTransform()).component.localId, transformBefore.component.localId);
    ASSERT_EQ(replaced->GetComponents().size(), 1u);
    DeimosForge::Level::ComponentRuntimeState componentAfter = RuntimeLevel::GetRuntimeState(*replaced->GetComponents()[0]);
    EXPECT_EQ(componentAfter.component.localId, componentBefore.component.localId);
    EXPECT_EQ(componentAfter.component.isEnabled, componentBefore.component.isEnabled);
    EXPECT_EQ(componentAfter.engine.hasStarted, componentBefore.engine.hasStarted);
    level.EndPlay();
}

TEST(ReplacementTests, LevelOwnedEngineObjectsAreReplacedAndReferencesRemapped)
{
    RuntimeLevel level;
    LevelObject* player = *level.CreateObject(TestPlayer::StaticType());
    auto* rules = level.CreateEngineObject<TestRules>();
    ASSERT_NE(rules, nullptr);
    rules->m_score = 12;
    rules->m_target = player;
    Core::Guid id = player->GetId();
    ReplaceTypes(level, { &TestPlayer::StaticType(), &TestRules::StaticType() });

    ASSERT_EQ(level.GetEngineObjects().size(), 1u);
    auto* replacedRules = Reflection::Cast<TestRules>(level.GetEngineObjects()[0].get());
    ASSERT_NE(replacedRules, nullptr);
    EXPECT_EQ(replacedRules->m_score, 12);
    EXPECT_EQ(replacedRules->m_target, level.FindObject(id));
    EXPECT_EQ(level.CreateEngineObject(LevelObject::StaticType()), nullptr);
}

TEST(ReplacementTests, CarriedPointersToARemovedClassAreCleared)
{
    for (bool replacesRules : { false, true })
    {
        RuntimeLevel level;
        LevelObject* player = *level.CreateObject(TestPlayer::StaticType());
        Core::Guid id = player->GetId();
        auto* rules = level.CreateEngineObject<TestRules>();
        rules->m_target = player;
        rules->m_player = static_cast<TestPlayer*>(player);
        UnloadedTypes removed({ &TestPlayer::StaticType() });
        ReplaceTypes(level, { &TestPlayer::StaticType(), replacesRules ? &TestRules::StaticType() : &TestPlayer::StaticType() });

        auto* carried = Reflection::Cast<TestRules>(level.GetEngineObjects()[0].get());
        ASSERT_NE(carried, nullptr);
        EXPECT_EQ(carried->m_target, level.FindObject(id));
        EXPECT_EQ(carried->m_player, nullptr);
    }
}

TEST(LevelTests, CloneLevelCopiesForPlayMode)
{
    RuntimeLevel level;
    auto* player = static_cast<TestPlayer*>(*level.CreateObject(TestPlayer::StaticType()));
    player->m_lives = 2;
    std::unique_ptr<RuntimeLevel> copy = LevelSerializer::CloneLevel(level);
    auto* copied = Reflection::Cast<TestPlayer>(copy->FindObject(player->GetId()));
    ASSERT_NE(copied, nullptr);
    EXPECT_NE(copied, player);
    copied->m_lives = 7;
    EXPECT_EQ(player->m_lives, 2);
}

TEST(AssetDatabaseTests, CreatesMetaAndCooksWithSourceHash)
{
    TempProject project;
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    Serialization::JsonDocument content;
    content.SetObject();
    content.AddMember("$asset", "LevelCollection", content.GetAllocator());
    content.AddMember("name", "Streamed", content.GetAllocator());
    Core::Guid guid = database.CreateJsonAsset("Maps/Area.collection", content);
    ASSERT_TRUE(guid.IsValid());
    EXPECT_TRUE(std::filesystem::exists(project.Root() / "Assets" / "Maps" / "Area.collection.meta"));

    auto asset = database.Load<LevelCollectionAsset>(guid);
    ASSERT_TRUE(Tests::Succeeded(asset));
    EXPECT_EQ(Serialization::GetString(asset->GetDocument(), "name"), "Streamed");
    EXPECT_TRUE(std::filesystem::exists(database.GetCookedDirectory() / (guid.ToString() + ".bin")));

    database.Close();
    database.Open(project.Root());
    EXPECT_EQ(database.FindRecordByPath("Maps/Area.collection")->guid, guid);

    content["name"].SetString("Changed");
    ASSERT_TRUE(database.SaveJsonAsset(guid, content));
    auto reloaded = database.Load<LevelCollectionAsset>(guid);
    EXPECT_EQ(Serialization::GetString(reloaded->GetDocument(), "name"), "Changed");
}

TEST(LevelObjectLinkTests, InstancesFollowAssetAndKeepOverrides)
{
    TempProject project;
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();

    RuntimeLevel authoring;
    auto* source = static_cast<TestPlayer*>(*authoring.CreateObject(TestPlayer::StaticType()));
    source->SetName("Enemy");
    source->m_lives = 3;
    auto* sourceComponent = *source->AddComponent<RecordingComponent>();
    sourceComponent->m_power = 1.0f;
    LevelObject* sourceChild = *authoring.CreateObject(LevelObject::StaticType(), nullptr, source);
    sourceChild->SetName("Hat");

    Serialization::JsonDocument document;
    LevelSerializer::MakeLevelObjectDocument(*source, document, Assets::AssetType::LevelObjectVariant);
    Core::Guid asset = database.CreateJsonAsset("Enemy.variant", document);
    ASSERT_TRUE(asset.IsValid());

    RuntimeLevel level;
    LevelObject* first = *LevelSerializer::Instantiate(level, asset, nullptr, nullptr);
    LevelObject* second = *LevelSerializer::Instantiate(level, asset, nullptr, nullptr);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    EXPECT_NE(first->GetId(), second->GetId());
    EXPECT_NE(first->GetChildren()[0]->GetId(), second->GetChildren()[0]->GetId());
    EXPECT_TRUE(first->GetLink().isRoot);
    EXPECT_EQ(first->GetChildren()[0]->GetLinkRoot(), first);

    auto* firstPlayer = Reflection::Cast<TestPlayer>(first);
    firstPlayer->m_lives = 99;
    first->GetTransform().SetLocalPosition({ 5.0f, 0.0f, 0.0f });
    EXPECT_TRUE(LevelSerializer::IsPropertyOverridden(*first, nullptr, "m_lives"));
    EXPECT_FALSE(LevelSerializer::IsPropertyOverridden(*first, nullptr, "m_moveSpeed"));
    EXPECT_FALSE(LevelSerializer::IsPropertyOverridden(*first, &first->GetTransform(), "m_localPosition"));
    auto overrides = LevelSerializer::ComputeOverrides(*first);
    ASSERT_EQ(overrides.size(), 1u);
    EXPECT_EQ(overrides[0].property, "m_lives");

    Serialization::JsonDocument collectionDocument;
    LevelSerializer::WriteCollection(*level.GetDefaultCollection(), collectionDocument, collectionDocument.GetAllocator());
    std::string text = Serialization::WriteJson(collectionDocument);
    EXPECT_NE(text.find("\"levelObject\""), std::string::npos);
    EXPECT_EQ(text.find("m_moveSpeed"), std::string::npos);

    RuntimeLevel reloaded;
    LevelCollection* reloadedCollection = reloaded.AddCollection("Main");
    LevelSerializer::ReadCollection(reloaded, *reloadedCollection, collectionDocument);
    auto* reloadedFirst = Reflection::Cast<TestPlayer>(reloaded.FindObject(first->GetId()));
    ASSERT_NE(reloadedFirst, nullptr);
    EXPECT_EQ(reloadedFirst->m_lives, 99);
    ExpectNear(reloadedFirst->GetTransform().GetPosition(), { 5.0f, 0.0f, 0.0f });
    EXPECT_EQ(reloadedFirst->GetChildren()[0]->GetId(), first->GetChildren()[0]->GetId());

    Core::Guid firstId = first->GetId();
    Core::Guid secondId = second->GetId();
    auto* secondComponent = second->GetComponent<RecordingComponent>();
    secondComponent->m_power = 8.0f;
    ASSERT_TRUE(LevelSerializer::ApplyPropertyToAsset(*second, secondComponent, "m_power"));
    LevelSerializer::RefreshLinkedInstances(level, asset);

    auto* refreshedFirst = Reflection::Cast<TestPlayer>(level.FindObject(firstId));
    ASSERT_NE(refreshedFirst, nullptr);
    EXPECT_EQ(refreshedFirst->m_lives, 99);
    EXPECT_EQ(refreshedFirst->GetComponent<RecordingComponent>()->m_power, 8.0f);
    LevelObject* refreshedSecond = level.FindObject(secondId);
    EXPECT_FALSE(LevelSerializer::IsPropertyOverridden(*refreshedSecond, refreshedSecond->GetComponent<RecordingComponent>(), "m_power"));

    LevelSerializer::RevertProperty(*refreshedFirst, nullptr, "m_lives");
    EXPECT_EQ(refreshedFirst->m_lives, 3);
    EXPECT_TRUE(LevelSerializer::ComputeOverrides(*refreshedFirst).empty());
}

TEST(LevelObjectLinkTests, TemplatesCannotBeInstantiated)
{
    TempProject project;
    RuntimeLevel authoring;
    LevelObject* source = *authoring.CreateObject(LevelObject::StaticType());
    Serialization::JsonDocument document;
    LevelSerializer::MakeLevelObjectDocument(*source, document, Assets::AssetType::LevelObjectTemplate);
    Core::Guid templateAsset = Assets::AssetDatabase::Get().CreateJsonAsset("Base.template", document);
    ASSERT_TRUE(templateAsset.IsValid());
    RuntimeLevel level;
    Core::Result<LevelObject*> placed = LevelSerializer::Instantiate(level, templateAsset, nullptr, nullptr);
    ASSERT_FALSE(placed);
    EXPECT_EQ(placed.GetError().GetId(), Core::EngineText::TemplateNotPlaceable);
}

TEST(LevelTests, UnreadableCollectionsAreNeverOverwritten)
{
    for (const std::string& damaged : { std::string("<<<<<<< HEAD\n{}"), std::string("[]") })
    {
        TempProject project;
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        Core::Result<Core::Guid> asset = LevelSerializer::CreateLevelAsset("Map.level");
        ASSERT_TRUE(Tests::Succeeded(asset));
        Core::Guid broken = database.GetRecords(Assets::AssetType::LevelCollection).front().guid;
        std::filesystem::path file = database.GetAbsolutePath(*database.FindRecord(broken));
        ASSERT_TRUE(Core::FileSystem::WriteText(file, damaged));
        database.Refresh();

        Core::Result<std::unique_ptr<RuntimeLevel>> loaded = LevelSerializer::LoadLevel(*asset);
        ASSERT_TRUE(Tests::Succeeded(loaded));
        RuntimeLevel& level = **loaded;
        ASSERT_EQ(level.GetCollections().size(), 1u);
        LevelCollection* unreadable = level.FindCollection(broken);
        ASSERT_NE(unreadable, nullptr);
        EXPECT_TRUE(unreadable->IsUnreadable());
        EXPECT_NE(level.GetDefaultCollection(), unreadable);
        EXPECT_TRUE(LevelSerializer::SaveLevel(level));
        EXPECT_EQ(Core::FileSystem::ReadText(file), damaged);

        ASSERT_TRUE(Tests::Succeeded(level.CreateObject(LevelObject::StaticType(), unreadable)));
        unreadable->SetDirty(true);
        EXPECT_FALSE(LevelSerializer::SaveLevel(level));
        EXPECT_TRUE(unreadable->IsDirty());
        EXPECT_EQ(Core::FileSystem::ReadText(file), damaged);
        EXPECT_TRUE(LevelSerializer::CloneLevel(level)->FindCollection(broken)->IsUnreadable());

        Core::Result<std::unique_ptr<RuntimeLevel>> reopened = LevelSerializer::LoadLevel(*asset);
        ASSERT_TRUE(Tests::Succeeded(reopened));
        EXPECT_NE((*reopened)->FindCollection(broken), nullptr);
    }
}

TEST(LevelTests, AFailedLevelFileKeepsTheUnsavedChanges)
{
    TempProject project;
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    Core::Result<Core::Guid> asset = LevelSerializer::CreateLevelAsset("Map.level");
    ASSERT_TRUE(Tests::Succeeded(asset));
    Core::Result<std::unique_ptr<RuntimeLevel>> loaded = LevelSerializer::LoadLevel(*asset);
    ASSERT_TRUE(Tests::Succeeded(loaded));
    LevelCollection* collection = (*loaded)->GetDefaultCollection();
    collection->SetDirty(true);

    std::filesystem::path blocked = database.GetAbsolutePath(*database.FindRecord(*asset));
    blocked += Core::FileSystem::TempExtension;
    ASSERT_TRUE(std::filesystem::create_directory(blocked));
    EXPECT_FALSE(LevelSerializer::SaveLevel(**loaded));
    EXPECT_TRUE(collection->IsDirty());

    std::filesystem::remove(blocked);
    EXPECT_TRUE(LevelSerializer::SaveLevel(**loaded));
    EXPECT_FALSE(collection->IsDirty());
}

TEST(LevelTests, AHierarchyThatCannotBeReadBackIsNotSaved)
{
    TempProject project;
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    Core::Result<Core::Guid> asset = LevelSerializer::CreateLevelAsset("Map.level");
    ASSERT_TRUE(Tests::Succeeded(asset));
    Core::Result<std::unique_ptr<RuntimeLevel>> loaded = LevelSerializer::LoadLevel(*asset);
    ASSERT_TRUE(Tests::Succeeded(loaded));
    RuntimeLevel& level = **loaded;
    LevelCollection* collection = level.GetDefaultCollection();
    std::filesystem::path file = database.GetAbsolutePath(*database.FindRecord(collection->GetAsset()));
    LevelObject* deepest = nullptr;
    auto nest = [&](size_t count)
    {
        while (level.GetObjectCount() < count)
        {
            deepest = *level.CreateObject(LevelObject::StaticType(), collection, deepest);
        }
        collection->SetDirty(true);
    };

    nest(200);
    ASSERT_TRUE(LevelSerializer::SaveLevel(level));
    std::optional<std::string> saved = Core::FileSystem::ReadText(file);

    nest(300);
    EXPECT_FALSE(LevelSerializer::SaveLevel(level));
    EXPECT_TRUE(collection->IsDirty());
    EXPECT_EQ(Core::FileSystem::ReadText(file), saved);
    Core::Result<std::unique_ptr<RuntimeLevel>> reopened = LevelSerializer::LoadLevel(*asset);
    ASSERT_TRUE(Tests::Succeeded(reopened));
    EXPECT_EQ((*reopened)->GetObjectCount(), 200u);

    Serialization::JsonDocument document;
    LevelSerializer::WriteCollection(*collection, document, document.GetAllocator());
    ASSERT_TRUE(Serialization::SaveJsonFile(file, document));
    database.Refresh();
    EXPECT_FALSE(database.CookAsset(*database.FindRecord(collection->GetAsset()))) << "a file written outside the editor must not be shipped";
}

TEST(LevelTests, ObjectsMayDestroyThemselvesWhilePlayEnds)
{
    Tests::LifecycleLog().clear();
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(LevelObject::StaticType());
    ASSERT_TRUE(Tests::Succeeded(level.CreateObject(LevelObject::StaticType(), nullptr, parent)));
    ASSERT_TRUE(Tests::Succeeded(parent->AddComponent<Tests::DestroysOwnerAtGameEnd>()));
    ASSERT_TRUE(Tests::Succeeded(parent->AddComponent<Tests::RecordingComponent>()));
    LevelObject* survivor = *level.CreateObject(LevelObject::StaticType());
    ASSERT_TRUE(Tests::Succeeded(survivor->AddComponent<Tests::RemovesItselfOnDisable>()));
    ASSERT_TRUE(Tests::Succeeded(survivor->AddComponent<Tests::RecordingComponent>()));
    level.BeginPlay();
    level.Update(1.0f / 60.0f);
    level.EndPlay();

    const std::vector<std::string>& log = Tests::LifecycleLog();
    EXPECT_EQ(std::count(log.begin(), log.end(), "DestroysOwner:End"), 1);
    EXPECT_EQ(std::count(log.begin(), log.end(), "DestroysOwner:Destroy"), 1);
    EXPECT_EQ(std::count(log.begin(), log.end(), "RemovesItself:Disable"), 1);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:End"), 2);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Destroy"), 2);
    ASSERT_EQ(level.GetObjectCount(), 1u);
    EXPECT_EQ(level.GetObjects().front().get(), survivor);
    EXPECT_EQ(survivor->GetComponents().size(), 1u);
}

TEST(LevelTests, ChildrenCreatedWhileTheirParentIsDestroyedDieWithIt)
{
    Tests::LifecycleLog().clear();
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(LevelObject::StaticType());
    LevelObject* child = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
    ASSERT_TRUE(Tests::Succeeded(parent->AddComponent<Tests::CreatesChildOnDestroy>()));
    Core::Result<Tests::CreatesChildOnDestroy*> underChild = parent->AddComponent<Tests::CreatesChildOnDestroy>();
    ASSERT_TRUE(Tests::Succeeded(underChild));
    (*underChild)->m_childParent = child;
    LevelObject* survivor = *level.CreateObject(LevelObject::StaticType());
    level.BeginPlay();
    level.Update(1.0f / 60.0f);
    parent->Destroy();
    level.Update(1.0f / 60.0f);

    const std::vector<std::string>& log = Tests::LifecycleLog();
    ASSERT_EQ(level.GetObjectCount(), 1u);
    EXPECT_EQ(level.GetObjects().front().get(), survivor);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Load"), 2);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Disable"), 2);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Destroy"), 2);
}

TEST(LevelTests, ObjectsThatRespawnThemselvesOnDestroyAreStillRemoved)
{
    RuntimeLevel level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    ASSERT_TRUE(Tests::Succeeded(object->AddComponent<Tests::RespawnsItselfOnDestroy>()));
    level.BeginPlay();
    level.DestroyObjectImmediate(object);
    EXPECT_EQ(level.GetObjectCount(), 0u);
}

TEST(LevelTests, ObjectsCreatedWhileTheirCollectionIsRemovedAreRemovedWithIt)
{
    Tests::LifecycleLog().clear();
    RuntimeLevel level;
    LevelObject* survivor = *level.CreateObject(LevelObject::StaticType(), level.AddCollection("Main"));
    LevelCollection* removed = level.AddCollection("Removed");
    LevelObject* object = *level.CreateObject(LevelObject::StaticType(), removed);
    ASSERT_TRUE(Tests::Succeeded(object->AddComponent<Tests::CreatesRootOnDestroy>()));
    level.BeginPlay();
    level.Update(1.0f / 60.0f);
    level.RemoveCollection(removed);

    const std::vector<std::string>& log = Tests::LifecycleLog();
    EXPECT_EQ(level.GetCollections().size(), 1u);
    ASSERT_EQ(level.GetObjectCount(), 1u);
    EXPECT_EQ(level.GetObjects().front().get(), survivor);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Load"), 1);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Disable"), 1);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Destroy"), 1);
}

TEST(LevelTests, ComponentsMayAddComponentsWhileInitializing)
{
    Tests::LifecycleLog().clear();
    auto object = std::make_unique<LevelObject>();
    ASSERT_TRUE(Tests::Succeeded(object->AddComponent<Tests::AddsComponentsOnInitialize>()));
    ASSERT_TRUE(Tests::Succeeded(object->AddComponent<Tests::RecordingComponent>()));
    RuntimeLevel level;
    LevelObject* adopted = level.AdoptObject(std::move(object), nullptr, nullptr, Level::Initialization::Immediate);
    const std::vector<std::string>& log = Tests::LifecycleLog();
    EXPECT_EQ(adopted->GetComponents().size(), static_cast<size_t>(Tests::AddsComponentsOnInitialize::AddedCount + 2));
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Initialize"), Tests::AddsComponentsOnInitialize::AddedCount + 1);
}

TEST(LevelTests, EngineObjectsMayCreateOthersWhileBeingDestroyed)
{
    constexpr size_t Created = static_cast<size_t>(Tests::CreatesObjectsAtGameEnd::CreatedCount);
    RuntimeLevel level;
    level.BeginPlay();
    level.DestroyEngineObject(level.CreateEngineObject<Tests::CreatesObjectsAtGameEnd>());
    level.CreateEngineObject<Tests::CreatesObjectsAtGameEnd>();
    level.Update(1.0f / 60.0f);
    EXPECT_EQ(level.GetEngineObjects().size(), Created + 1);
    level.EndPlay();
    EXPECT_EQ(level.GetEngineObjects().size(), 2 * Created + 1);
}

TEST(LevelTests, ChildrenAttachedAfterTheLastDestroyCallbackLoseTheirParent)
{
    LifecycleLog().clear();
    RuntimeLevel level;
    LevelObject* parent = *level.CreateObject(LevelObject::StaticType());
    Core::Guid parentId = parent->GetId();
    LevelObject* late = nullptr;
    level.OnObjectDestroyed.Subscribe([&](LevelObject& object)
    {
        if (object.GetId() == parentId)
        {
            late = *level.CreateObject(LevelObject::StaticType(), nullptr, &object);
            ASSERT_TRUE(Tests::Succeeded(late->AddComponent<RecordingComponent>()));
        }
    });
    level.BeginPlay();
    level.DestroyObjectImmediate(parent);
    ASSERT_NE(late, nullptr);
    ASSERT_EQ(level.GetObjectCount(), 1u);
    ASSERT_EQ(late->GetParent(), nullptr);
    EXPECT_TRUE(late->IsPendingDestroy());
    level.Update(0.016f);
    EXPECT_EQ(level.GetObjectCount(), 0u);
    EXPECT_TRUE(Contains(LifecycleLog(), "component:Destroy"));
}

TEST(LevelTests, ObjectsMovedBelowADyingObjectAreDestroyedOnce)
{
    LifecycleLog().clear();
    RuntimeLevel level;
    LevelObject* first = *level.CreateObject(LevelObject::StaticType());
    LevelObject* trigger = *level.CreateObject(LevelObject::StaticType(), nullptr, first);
    LevelObject* target = *level.CreateObject(LevelObject::StaticType(), nullptr, first);
    LevelObject* moved = *level.CreateObject(LevelObject::StaticType());
    ASSERT_TRUE(Tests::Succeeded(moved->AddComponent<RecordingComponent>()));
    Core::Result<RunsActionOnDestroy*> action = trigger->AddComponent<RunsActionOnDestroy>();
    ASSERT_TRUE(Tests::Succeeded(action));
    (*action)->m_action = [&] { moved->SetParent(target); };
    level.BeginPlay();
    level.Update(0.016f);
    first->Destroy();
    moved->Destroy();
    level.Update(0.016f);

    const std::vector<std::string>& log = LifecycleLog();
    EXPECT_EQ(level.GetObjectCount(), 0u);
    EXPECT_EQ(std::count(log.begin(), log.end(), "component:Destroy"), 1);
}

TEST(LevelTests, ObjectsDeactivatedWhileTheyStartStayInactive)
{
    auto deactivateOwner = [](Level::LevelObjectComponent& component) { component.GetOwner()->SetActive(false); };
    for (auto action : { &RunsActionOnActivation::m_loadAction, &RunsActionOnActivation::m_enableAction })
    {
        LifecycleLog().clear();
        RuntimeLevel level;
        LevelObject* object = *level.CreateObject(LevelObject::StaticType());
        ((*object->AddComponent<RunsActionOnActivation>())->*action) = deactivateOwner;
        RecordingComponent* recording = *object->AddComponent<RecordingComponent>();
        level.BeginPlay();
        level.Update(1.0f / 60.0f);
        const std::vector<std::string>& log = LifecycleLog();
        EXPECT_EQ(std::count(log.begin(), log.end(), "component:Enable"), std::count(log.begin(), log.end(), "component:Disable"));
        EXPECT_EQ(recording->m_updates, 0);

        (object->GetComponent<RunsActionOnActivation>()->*action) = nullptr;
        object->SetActive(true);
        level.Update(1.0f / 60.0f);
        EXPECT_EQ(recording->m_updates, 1);
    }
}

TEST(LevelTests, ComponentsDisabledWhileTheyLoadStayDisabled)
{
    RuntimeLevel level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    RunsActionOnActivation* component = *object->AddComponent<RunsActionOnActivation>();
    int enabledCount = 0;
    component->m_loadAction = [](Level::LevelObjectComponent& self) { self.SetEnabled(false); };
    component->m_enableAction = [&](Level::LevelObjectComponent&) { ++enabledCount; };
    object->SetActive(false);
    level.BeginPlay();
    object->SetActive(true);
    EXPECT_EQ(enabledCount, 0);
    component->SetEnabled(true);
    EXPECT_EQ(enabledCount, 1);
}

TEST(LevelTests, EveryKindThatUpdatesIsProfiledUnderItsName)
{
    RuntimeLevel level;
    for (int index = 0; index < 3; ++index)
    {
        LevelObject* object = *level.CreateObject(index > 0 ? TestPlayer::StaticType() : LevelObject::StaticType());
        ASSERT_TRUE(object->AddComponent<RecordingComponent>());
        ASSERT_TRUE(object->AddComponent<ReferencingComponent>());
    }
    level.BeginPlay();
    std::vector<Core::ProfileFrame> frames;
    Core::ProfileRecorder recorder([&](const Core::ProfileFrame& frame) { frames.push_back(frame); });
    level.Update(0.016f);
    Core::Profiler::EndFrame();
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].nodes.size(), 1u);
    EXPECT_EQ(frames[0].nodes[0].name, "Level.Update");
    std::map<std::string, int> calls;
    for (const Core::ProfileNode& part : frames[0].nodes[0].children)
    {
        if (part.name == "Updates")
        {
            for (const Core::ProfileNode& type : part.children)
            {
                EXPECT_TRUE(calls.emplace(type.name, type.calls).second) << type.name;
            }
        }
    }
    EXPECT_EQ(calls["RecordingComponent"], 3);
    EXPECT_EQ(calls["TestPlayer"], 2);
    EXPECT_FALSE(calls.contains("ReferencingComponent")) << "it has no update";
}
