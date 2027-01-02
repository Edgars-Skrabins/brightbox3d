#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Framework/Camera.h"
#include "Level/Level.h"
#include "Level/LevelAssets.h"
#include "Level/LevelSerializer.h"
#include "Level/LevelTestTypes.h"
#include "Level/UnloadedTypes.h"
#include "Runtime/LevelObjectAssetMigration.h"
#include "Runtime/Project.h"
#include "Serialization/Json.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace DeimosForge;
using namespace DeimosForge::Tests;
using DeimosForge::Level::LevelObject;
using DeimosForge::Level::LevelObjectLibrary;
using DeimosForge::Level::LevelObjectVariantAsset;
using DeimosForge::Level::LevelSerializer;
using RuntimeLevel = DeimosForge::Level::Level;

namespace
{
    class VariantProject
    {
    public:
        VariantProject()
        {
            m_root = Tests::MakeTempDirectory("Variants");
            std::filesystem::create_directories(m_root / "Assets");
        }

        ~VariantProject()
        {
            Assets::AssetDatabase::Get().Close();
            LevelObjectLibrary::Get().Clear();
            std::error_code error;
            std::filesystem::remove_all(m_root, error);
        }

        void Open() { Assets::AssetDatabase::Get().Open(m_root); }
        const std::filesystem::path& Root() const { return m_root; }

    private:
        std::filesystem::path m_root;
    };

    Core::Guid CreateTemplate(int lives, float moveSpeed)
    {
        RuntimeLevel authoring;
        auto* source = static_cast<TestPlayer*>(*authoring.CreateObject(TestPlayer::StaticType()));
        source->SetName("Enemy");
        source->m_lives = lives;
        source->m_moveSpeed = moveSpeed;
        Serialization::JsonDocument document;
        LevelSerializer::MakeLevelObjectDocument(*source, document, Assets::AssetType::LevelObjectTemplate);
        return Assets::AssetDatabase::Get().CreateJsonAsset("Enemy.template", document);
    }

    Core::Guid CreateVariant(const Core::Guid& parent, int lives, const std::string& path)
    {
        Serialization::JsonDocument linked;
        linked.SetObject();
        linked.AddMember("levelObject", Serialization::MakeString(parent.ToString(), linked.GetAllocator()), linked.GetAllocator());
        RuntimeLevel scratch;
        auto* variant = static_cast<TestPlayer*>(LevelSerializer::ReadObject(scratch, nullptr, nullptr, linked, Level::Initialization::Deferred));
        if (!variant)
        {
            return {};
        }
        variant->m_lives = lives;
        Serialization::JsonDocument document;
        LevelSerializer::MakeLevelObjectDocument(*variant, document, Assets::AssetType::LevelObjectVariant);
        return Assets::AssetDatabase::Get().CreateJsonAsset(path, document);
    }

    void EditAsset(const Core::Guid& asset, const std::function<void(TestPlayer&)>& change)
    {
        RuntimeLevel editing;
        auto* root = static_cast<TestPlayer*>(*LevelSerializer::OpenAsset(editing, nullptr, asset));
        ASSERT_NE(root, nullptr);
        change(*root);
        ASSERT_TRUE(LevelSerializer::SaveAsset(*root, asset));
    }
}

TEST(VariantTests, TemplateEditsReachVariantsExceptOverrides)
{
    VariantProject project;
    project.Open();
    Core::Guid templateAsset = CreateTemplate(3, 600.0f);
    Core::Guid variant = CreateVariant(templateAsset, 5, "Brute.variant");
    ASSERT_TRUE(variant.IsValid());
    EXPECT_EQ(Assets::AssetDatabase::Get().Load<LevelObjectVariantAsset>(variant)->GetParentTemplate(), templateAsset);

    EditAsset(templateAsset, [](TestPlayer& root)
    {
        root.m_lives = 9;
        root.m_moveSpeed = 700.0f;
    });
    LevelObjectLibrary::Get().Clear();

    RuntimeLevel level;
    auto* placed = static_cast<TestPlayer*>(*LevelSerializer::Instantiate(level, variant, nullptr, nullptr));
    ASSERT_NE(placed, nullptr);
    EXPECT_EQ(placed->m_lives, 5);
    EXPECT_FLOAT_EQ(placed->m_moveSpeed, 700.0f);
}

TEST(VariantTests, VariantEditsReachPlacedInstancesExceptOverrides)
{
    VariantProject project;
    project.Open();
    Core::Guid variant = CreateVariant(CreateTemplate(3, 600.0f), 5, "Brute.variant");
    RuntimeLevel level;
    auto* placed = static_cast<TestPlayer*>(*LevelSerializer::Instantiate(level, variant, nullptr, nullptr));
    ASSERT_NE(placed, nullptr);
    Core::Guid id = placed->GetId();
    placed->m_lives = 11;

    EditAsset(variant, [](TestPlayer& root) { root.m_moveSpeed = 800.0f; });
    LevelSerializer::RefreshLinkedInstances(level, variant);

    auto* refreshed = static_cast<TestPlayer*>(level.FindObject(id));
    ASSERT_NE(refreshed, nullptr);
    EXPECT_EQ(refreshed->m_lives, 11);
    EXPECT_FLOAT_EQ(refreshed->m_moveSpeed, 800.0f);
    EXPECT_TRUE(LevelSerializer::IsPropertyOverridden(*refreshed, nullptr, "m_lives"));
    EXPECT_FALSE(LevelSerializer::IsPropertyOverridden(*refreshed, nullptr, "m_moveSpeed"));
}

TEST(VariantTests, SpawnReturnsLinkedObjects)
{
    VariantProject project;
    project.Open();
    Core::Guid variant = CreateVariant(CreateTemplate(3, 600.0f), 5, "Brute.variant");
    RuntimeLevel level;
    Assets::AssetReference<LevelObjectVariantAsset> reference(variant);
    Core::Result<TestPlayer*> result = level.Spawn<TestPlayer>(reference, { 1.0f, 2.0f, 3.0f }, Math::Quaternion());
    ASSERT_TRUE(Tests::Succeeded(result));
    TestPlayer* spawned = *result;
    EXPECT_TRUE(spawned->GetLink().isRoot);
    EXPECT_EQ(spawned->GetLink().asset, variant);
    EXPECT_EQ(spawned->m_lives, 5);
    EXPECT_FLOAT_EQ(spawned->GetTransform().GetPosition().y, 2.0f);
    Core::Result<Framework::Camera*> wrongType = level.Spawn<Framework::Camera>(reference, {}, Math::Quaternion());
    ASSERT_FALSE(wrongType);
    EXPECT_EQ(wrongType.GetError().GetId(), Core::EngineText::NotLevelObjectType);
}

TEST(VariantTests, TemplatesAndVariantsOfVariantsAreRefused)
{
    VariantProject project;
    project.Open();
    Core::Guid templateAsset = CreateTemplate(3, 600.0f);
    Core::Guid variant = CreateVariant(templateAsset, 5, "Brute.variant");
    RuntimeLevel level;
    Core::Result<LevelObject*> placedTemplate = LevelSerializer::Instantiate(level, templateAsset, nullptr, nullptr);
    ASSERT_FALSE(placedTemplate);
    EXPECT_EQ(placedTemplate.GetError().GetId(), Core::EngineText::TemplateNotPlaceable);
    Core::Result<LevelObject*> spawnedTemplate = level.Spawn(Assets::AssetReference<LevelObjectVariantAsset>(templateAsset), {}, Math::Quaternion());
    ASSERT_FALSE(spawnedTemplate);
    EXPECT_EQ(spawnedTemplate.GetError().GetId(), Core::EngineText::TemplateNotPlaceable);
    Serialization::JsonDocument document;
    document.Parse(("{\"$asset\":\"LevelObjectVariant\",\"root\":{\"levelObject\":\"" + variant.ToString() + "\"}}").c_str());
    ASSERT_FALSE(document.HasParseError());
    Core::Guid nested = Assets::AssetDatabase::Get().CreateJsonAsset("Nested.variant", document);
    ASSERT_TRUE(nested.IsValid());
    Core::Result<LevelObject*> placedNested = LevelSerializer::Instantiate(level, nested, nullptr, nullptr);
    ASSERT_FALSE(placedNested);
    EXPECT_EQ(placedNested.GetError().GetId(), Core::EngineText::LevelObjectAssetUnreadable);
}

TEST(VariantTests, AssetsThatContainThemselvesAreNotReadForever)
{
    VariantProject project;
    project.Open();
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    auto create = [&](const std::string& path)
    {
        Serialization::JsonDocument empty(rapidjson::kObjectType);
        return database.CreateJsonAsset(path, empty);
    };
    auto save = [&](const Core::Guid& asset, const std::string& root)
    {
        Serialization::JsonDocument document;
        ASSERT_TRUE(Serialization::ParseJson("{\"root\":" + root + "}", document));
        ASSERT_TRUE(database.SaveJsonAsset(asset, document));
    };
    auto parentOf = [](const Core::Guid& child)
    {
        return R"({"id":"00000000000000010000000000000001","name":"Root","children":[{"id":"00000000000000020000000000000002","name":"Inner","levelObject":")" + child.ToString() + R"("}]})";
    };

    Core::Guid direct = create("Direct.variant");
    save(direct, parentOf(direct));
    RuntimeLevel level;
    Core::Result<LevelObject*> placed = LevelSerializer::Instantiate(level, direct, nullptr, nullptr);
    ASSERT_TRUE(Tests::Succeeded(placed));
    ASSERT_EQ((*placed)->GetChildren().size(), 1u);
    EXPECT_TRUE((*placed)->GetChildren()[0]->GetChildren().empty());
    EXPECT_FALSE((*placed)->GetChildren()[0]->GetMissingTypeName().empty());

    Core::Guid first = create("First.variant");
    Core::Guid second = create("Second.variant");
    save(first, parentOf(second));
    save(second, parentOf(first));
    EXPECT_TRUE(Tests::Succeeded(LevelSerializer::Instantiate(level, first, nullptr, nullptr)));
    EXPECT_TRUE(Tests::Succeeded(LevelSerializer::Instantiate(level, second, nullptr, nullptr)));

    Core::Guid templateAsset = create("Own.template");
    save(templateAsset, "{\"levelObject\":\"" + templateAsset.ToString() + "\"}");
    EXPECT_EQ(LevelObjectLibrary::Get().GetPrototype(templateAsset), nullptr);
}

TEST(VariantTests, AVariantMadeFromAVariantStandsOnItsOwn)
{
    VariantProject project;
    project.Open();
    Core::Guid copy = CreateVariant(CreateVariant(CreateTemplate(3, 600.0f), 5, "Brute.variant"), 7, "Copy.variant");
    ASSERT_TRUE(copy.IsValid());
    EXPECT_FALSE(Assets::AssetDatabase::Get().Load<LevelObjectVariantAsset>(copy)->GetParentTemplate().IsValid());
    RuntimeLevel level;
    Core::Result<LevelObject*> placed = LevelSerializer::Instantiate(level, copy, nullptr, nullptr);
    ASSERT_TRUE(Tests::Succeeded(placed));
    EXPECT_EQ(static_cast<TestPlayer*>(*placed)->m_lives, 7);
}

TEST(VariantTests, EditsToAnInstanceOfAMissingVariantAreWritten)
{
    const char* json = R"({"id":"0123456789abcdef0123456789abcdef","levelObject":"fedcba9876543210fedcba9876543210","name":"Ghost","active":false,"transform":{"m_localPosition":[1,2,3]},"overrides":[{"property":"m_lives","value":4}],"attachTo":"00000000000000010000000000000001","children":[{"id":"00000000000000020000000000000002","name":"Unknown Place","attachTo":"00000000000000030000000000000003"},{"id":"00000000000000040000000000000004","name":"Own"}]})";
    Serialization::JsonDocument document;
    ASSERT_TRUE(Serialization::ParseJson(json, document));
    RuntimeLevel level;
    LevelObject* ghost = LevelSerializer::ReadObject(level, nullptr, nullptr, document);
    ASSERT_NE(ghost, nullptr);
    EXPECT_FALSE(ghost->IsActiveSelf());
    ASSERT_EQ(ghost->GetChildren().size(), 1u);
    EXPECT_EQ(ghost->GetChildren()[0]->GetName(), "Own");
    ghost->SetName("Renamed");
    ghost->SetActive(true);
    ghost->GetTransform().SetLocalPosition({ 987, 0, 0 });
    (*level.CreateObject(LevelObject::StaticType(), nullptr, ghost))->SetName("Added");

    Serialization::JsonDocument written;
    LevelSerializer::WriteObject(*ghost, written, written.GetAllocator());
    EXPECT_EQ(Serialization::GetString(written, "name"), "Renamed");
    EXPECT_TRUE(Serialization::GetBool(written, "active"));
    EXPECT_FALSE(written.HasMember("attachTo"));
    ASSERT_EQ(written["overrides"].Size(), 1u);
    ASSERT_EQ(written["children"].Size(), 3u);
    EXPECT_EQ(Serialization::GetString(written["children"][0], "name"), "Own");
    EXPECT_EQ(Serialization::GetString(written["children"][1], "name"), "Added");
    EXPECT_EQ(Serialization::GetString(written["children"][2], "attachTo"), "00000000000000030000000000000003");

    RuntimeLevel again;
    LevelObject* restored = LevelSerializer::ReadObject(again, nullptr, nullptr, written);
    ASSERT_NE(restored, nullptr);
    EXPECT_FLOAT_EQ(restored->GetTransform().GetLocalPosition().x, 987.0f);
    EXPECT_EQ(restored->GetChildren().size(), 2u);
}

TEST(VariantTests, OverridesOfUnknownClassesAreKept)
{
    VariantProject project;
    project.Open();
    RuntimeLevel authoring;
    auto* source = static_cast<TestPlayer*>(*authoring.CreateObject(TestPlayer::StaticType()));
    ASSERT_TRUE(source->AddComponent<RecordingComponent>());
    Serialization::JsonDocument asset;
    LevelSerializer::MakeLevelObjectDocument(*source, asset, Assets::AssetType::LevelObjectVariant);
    Core::Guid variant = Assets::AssetDatabase::Get().CreateJsonAsset("Hero.variant", asset);

    Serialization::JsonDocument saved;
    {
        RuntimeLevel level;
        auto* placed = static_cast<TestPlayer*>(*LevelSerializer::Instantiate(level, variant, nullptr, nullptr));
        placed->m_lives = 7;
        placed->GetComponent<RecordingComponent>()->m_label = "changed";
        placed->GetComponent<RecordingComponent>()->SetEnabled(false);
        LevelSerializer::WriteObject(*placed, saved, saved.GetAllocator());
        ASSERT_EQ(saved["overrides"].Size(), 3u);
    }

    RuntimeLevel level;
    UnloadedTypes unloaded({ &TestPlayer::StaticType(), &RecordingComponent::StaticType() });
    LevelObject* placeholder = LevelSerializer::ReadObject(level, nullptr, nullptr, saved);
    ASSERT_EQ(placeholder->GetMissingTypeName(), "TestPlayer");
    Core::Guid id = placeholder->GetId();
    Serialization::JsonDocument kept;
    LevelSerializer::WriteObject(*placeholder, kept, kept.GetAllocator());
    EXPECT_EQ(Serialization::WriteJson(kept), Serialization::WriteJson(saved));

    unloaded.ReturnTo(level);
    auto* returned = static_cast<TestPlayer*>(level.FindObject(id));
    ASSERT_EQ(&returned->GetType(), &TestPlayer::StaticType());
    EXPECT_EQ(returned->m_lives, 7);
    EXPECT_EQ(returned->GetComponent<RecordingComponent>()->m_label, "changed");
    EXPECT_FALSE(returned->GetComponent<RecordingComponent>()->IsEnabled());
    Serialization::JsonDocument written;
    LevelSerializer::WriteObject(*returned, written, written.GetAllocator());
    EXPECT_EQ(Serialization::WriteJson(written), Serialization::WriteJson(saved));
}

TEST(VariantTests, OldLevelObjectFilesBecomeVariants)
{
    VariantProject project;
    std::filesystem::path assets = project.Root() / "Assets";
    Core::Guid guid = Core::Guid::Generate();
    RuntimeLevel authoring;
    LevelObject* source = *authoring.CreateObject(TestPlayer::StaticType());
    Serialization::JsonDocument document;
    LevelSerializer::MakeLevelObjectDocument(*source, document, Assets::AssetType::LevelObjectVariant);
    Serialization::SetMember(document, "$asset", Serialization::JsonValue("LevelObject", document.GetAllocator()), document.GetAllocator());
    ASSERT_TRUE(Serialization::SaveJsonFile(assets / "Old.levelobject", document));
    Serialization::JsonDocument meta;
    meta.SetObject();
    meta.AddMember("guid", Serialization::MakeString(guid.ToString(), meta.GetAllocator()), meta.GetAllocator());
    meta.AddMember("type", "LevelObject", meta.GetAllocator());
    ASSERT_TRUE(Serialization::SaveJsonFile(assets / "Old.levelobject.meta", meta));

    Runtime::Project fake;
    ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(project.Root(), "Variants")));
    ASSERT_TRUE(Tests::Succeeded(fake.Open(project.Root())));
    Core::Result<int> migrated = Runtime::MigrateLegacyLevelObjectAssets(fake);
    ASSERT_TRUE(Tests::Succeeded(migrated));
    EXPECT_EQ(*migrated, 1);
    EXPECT_FALSE(std::filesystem::exists(assets / "Old.levelobject"));
    EXPECT_TRUE(std::filesystem::exists(assets / "Old.variant"));
    project.Open();
    const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecord(guid);
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->type, Assets::AssetType::LevelObjectVariant);
    RuntimeLevel level;
    EXPECT_TRUE(Tests::Succeeded(LevelSerializer::Instantiate(level, guid, nullptr, nullptr)));
}
