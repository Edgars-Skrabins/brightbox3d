#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Level/Level.h"
#include "Level/LevelSerializer.h"
#include "Level/LevelTestTypes.h"
#include "Serialization/Json.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace BrightBox3D;
using namespace BrightBox3D::Tests;
using BrightBox3D::Level::LevelObject;
using BrightBox3D::Level::LevelObjectLibrary;
using BrightBox3D::Level::LevelSerializer;
using RuntimeLevel = BrightBox3D::Level::Level;

namespace
{
    class ObjectReferenceTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_root = MakeTempDirectory("References");
            Assets::AssetDatabase::Get().Open(m_root);
        }

        void TearDown() override
        {
            Assets::AssetDatabase::Get().Close();
            LevelObjectLibrary::Get().Clear();
            std::error_code error;
            std::filesystem::remove_all(m_root, error);
        }

        static LevelObject& Create(RuntimeLevel& level, const char* name, LevelObject* parent = nullptr)
        {
            LevelObject* object = *level.CreateObject(LevelObject::StaticType(), nullptr, parent);
            object->SetName(name);
            return *object;
        }

        static LevelObject& CreateTurret(RuntimeLevel& level)
        {
            LevelObject& turret = Create(level, "Turret");
            LevelObject& barrel = Create(level, "Barrel", &turret);
            Create(level, "Base", &turret);
            ReferencingComponent& component = **turret.AddComponent<ReferencingComponent>();
            component.m_target = &barrel;
            component.m_targets = { &turret, &barrel };
            return turret;
        }

        static Core::Guid CreateAsset(const LevelObject& source, Assets::AssetType type, const std::string& path)
        {
            Serialization::JsonDocument document;
            LevelSerializer::MakeLevelObjectDocument(source, document, type);
            return Assets::AssetDatabase::Get().CreateJsonAsset(path, document);
        }

        static Core::Guid CreateTurretVariant()
        {
            RuntimeLevel authoring;
            return CreateAsset(CreateTurret(authoring), Assets::AssetType::LevelObjectVariant, "Turret.variant");
        }

        static ReferencingComponent& References(LevelObject& object) { return *object.GetComponent<ReferencingComponent>(); }

        static void ExpectReferencesInside(LevelObject& turret, size_t target = 0)
        {
            ReferencingComponent& component = References(turret);
            EXPECT_EQ(component.m_target.Get(turret.GetLevel()), turret.GetChildren()[target]);
            ASSERT_EQ(component.m_targets.size(), 2u);
            EXPECT_EQ(component.m_targets[0].Get(turret.GetLevel()), &turret);
            EXPECT_EQ(component.m_targets[1].Get(turret.GetLevel()), turret.GetChildren()[0]);
        }

        std::filesystem::path m_root;
    };
}

TEST_F(ObjectReferenceTests, InstancesReferToTheirOwnChildren)
{
    Core::Guid variant = CreateTurretVariant();
    RuntimeLevel level;
    LevelObject* first = *LevelSerializer::Instantiate(level, variant, nullptr, nullptr);
    LevelObject* second = *LevelSerializer::Instantiate(level, variant, nullptr, nullptr);
    ExpectReferencesInside(*first);
    ExpectReferencesInside(*second);
    EXPECT_TRUE(LevelSerializer::ComputeOverrides(*first).empty());
    EXPECT_FALSE(LevelSerializer::IsPropertyOverridden(*first, &References(*first), "m_target"));
}

TEST_F(ObjectReferenceTests, DuplicatesReferToTheirOwnObjectsAndKeepOutsideReferences)
{
    Core::Guid variant = CreateTurretVariant();
    RuntimeLevel level;
    LevelObject& outside = Create(level, "Outside");
    LevelObject& group = Create(level, "Group");
    ReferencingComponent& groupReferences = **group.AddComponent<ReferencingComponent>();
    LevelObject* turret = *LevelSerializer::Instantiate(level, variant, nullptr, &group);
    groupReferences.m_target = turret->GetChildren()[0];
    groupReferences.m_targets = { &outside, turret };
    References(*turret).m_target = turret->GetChildren()[1];

    Serialization::JsonDocument snapshot;
    LevelSerializer::WriteObject(group, snapshot, snapshot.GetAllocator(), Level::LinkWriting::Preserve);
    LevelObject* copy = LevelSerializer::InstantiateNode(level, snapshot, nullptr, nullptr, Level::Initialization::Immediate);
    ASSERT_NE(copy, nullptr);
    LevelObject* copiedTurret = copy->GetChildren()[0];
    EXPECT_NE(copiedTurret, turret);
    EXPECT_EQ(References(*copy).m_target.Get(&level), copiedTurret->GetChildren()[0]);
    EXPECT_EQ(References(*copy).m_targets[0].Get(&level), &outside);
    EXPECT_EQ(References(*copy).m_targets[1].Get(&level), copiedTurret);
    ExpectReferencesInside(*copiedTurret, 1);
    ExpectReferencesInside(*turret, 1);
}

TEST_F(ObjectReferenceTests, ApplyAndRevertTranslateReferences)
{
    Core::Guid variant = CreateTurretVariant();
    RuntimeLevel level;
    LevelObject* first = *LevelSerializer::Instantiate(level, variant, nullptr, nullptr);
    LevelObject* second = *LevelSerializer::Instantiate(level, variant, nullptr, nullptr);
    Core::Guid secondId = second->GetId();
    References(*first).m_target = first->GetChildren()[1];
    EXPECT_TRUE(LevelSerializer::IsPropertyOverridden(*first, &References(*first), "m_target"));
    ASSERT_TRUE(LevelSerializer::ApplyPropertyToAsset(*first, &References(*first), "m_target"));
    LevelSerializer::RefreshLinkedInstances(level, variant);
    second = level.FindObject(secondId);
    ExpectReferencesInside(*second, 1);

    References(*second).m_target.Clear();
    LevelSerializer::RevertProperty(*second, &References(*second), "m_target");
    ExpectReferencesInside(*second, 1);
}

TEST_F(ObjectReferenceTests, VariantsOfATemplateKeepReferences)
{
    RuntimeLevel authoring;
    Core::Guid templateAsset = CreateAsset(CreateTurret(authoring), Assets::AssetType::LevelObjectTemplate, "Turret.template");
    Serialization::JsonDocument linked;
    linked.SetObject();
    linked.AddMember("levelObject", Serialization::MakeString(templateAsset.ToString(), linked.GetAllocator()), linked.GetAllocator());
    LevelObject* edited = LevelSerializer::ReadObject(authoring, nullptr, nullptr, linked, Level::Initialization::Deferred);
    ASSERT_NE(edited, nullptr);
    ExpectReferencesInside(*edited);
    References(*edited).m_target = edited->GetChildren()[1];
    Create(authoring, "Flag", edited);
    Core::Guid variant = CreateAsset(*edited, Assets::AssetType::LevelObjectVariant, "Turret.variant");

    RuntimeLevel level;
    LevelObject* first = *LevelSerializer::Instantiate(level, variant, nullptr, nullptr);
    LevelObject* second = *LevelSerializer::Instantiate(level, variant, nullptr, nullptr);
    ExpectReferencesInside(*first, 1);
    ExpectReferencesInside(*second, 1);
    EXPECT_EQ(first->GetChildren().size(), 3u);

    Core::Guid firstId = first->GetId();
    LevelSerializer::RefreshLinkedInstances(level, variant);
    EXPECT_EQ(level.FindObject(firstId)->GetChildren().size(), 3u);
}

TEST_F(ObjectReferenceTests, AssetsHoldingTwoInstancesKeepThemApart)
{
    Core::Guid variant = CreateTurretVariant();
    RuntimeLevel authoring;
    LevelObject& pair = Create(authoring, "Pair");
    ASSERT_TRUE(Tests::Succeeded(LevelSerializer::Instantiate(authoring, variant, nullptr, &pair)));
    ASSERT_TRUE(Tests::Succeeded(LevelSerializer::Instantiate(authoring, variant, nullptr, &pair)));
    Core::Guid pairVariant = CreateAsset(pair, Assets::AssetType::LevelObjectVariant, "Pair.variant");

    RuntimeLevel level;
    LevelObject* instance = *LevelSerializer::Instantiate(level, pairVariant, nullptr, nullptr);
    ASSERT_EQ(instance->GetChildren().size(), 2u);
    ExpectReferencesInside(*instance->GetChildren()[0]);
    ExpectReferencesInside(*instance->GetChildren()[1]);
}

TEST_F(ObjectReferenceTests, RefreshingAnInstanceInsideAnotherKeepsOneOfEach)
{
    Core::Guid variant = CreateTurretVariant();
    RuntimeLevel level;
    LevelObject* outer = *LevelSerializer::Instantiate(level, variant, nullptr, nullptr);
    LevelObject* inner = *LevelSerializer::Instantiate(level, variant, nullptr, outer);
    Core::Guid innerId = inner->GetId();
    size_t count = level.GetObjectCount();
    LevelSerializer::RefreshLinkedInstances(level, variant);
    EXPECT_EQ(level.GetObjectCount(), count);
    ASSERT_NE(level.FindObject(innerId), nullptr);
    ExpectReferencesInside(*level.FindObject(innerId));
}
