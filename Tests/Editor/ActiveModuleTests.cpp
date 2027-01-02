#include "Common/TestUtilities.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "EditorContext.h"
#include "GameBuilder.h"
#include "Level/Level.h"
#include "Level/MissingComponent.h"
#include "Physics/Collider.h"
#include "Physics/PhysicsWorld.h"
#include "Physics/Rigidbody.h"
#include "Reflection/TypeRegistry.h"
#include "Runtime/EnginePackages.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using Reflection::TypeRegistry;

namespace
{
    bool WasLogged(const std::string& message)
    {
        bool found = false;
        Core::Log::ForEach([&](const Core::LogEntry& entry) { found |= entry.message == message; });
        return found;
    }

    class ActiveModuleTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(m_root, "Small")));
            Core::Result<Runtime::ProjectPackages> packages = Runtime::ProjectPackages::Load(m_root);
            ASSERT_TRUE(Tests::Succeeded(packages));
            EXPECT_TRUE(packages->GetAll().empty());
            Core::Log::Clear();
        }

        void Open(const Runtime::ProjectPackages& packages)
        {
            ASSERT_TRUE(Tests::Succeeded(packages.Save(m_root)));
            ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
        }

        void TearDown() override { m_context.GetProjectService().CloseProject(); }

        Level::Level& GetLevel() { return *m_context.GetLevelService().GetEditLevel(); }

        std::filesystem::path m_root = Tests::MakeTempDirectory("ActiveModules");
        Editor::EditorContext m_context;
    };
}

TEST_F(ActiveModuleTests, APackageThatWasNotAddedIsNotThere)
{
    Open({});
    EXPECT_EQ(TypeRegistry::Find("Rigidbody"), nullptr);
    EXPECT_EQ(TypeRegistry::FindInactive("Rigidbody"), &Physics::Rigidbody::StaticType());
    EXPECT_EQ(TypeRegistry::FindEnum("MotionType"), nullptr);
    for (const Reflection::TypeInfo* type : TypeRegistry::GetDerived(Level::LevelObjectComponent::StaticType(), Reflection::AbstractTypes::Include))
    {
        EXPECT_NE(type->GetModuleName(), Physics::Rigidbody::StaticType().GetModuleName()) << type->GetName();
    }
    EXPECT_EQ(GetLevel().GetSubsystem<Physics::PhysicsWorld>(), nullptr);

    Open(Runtime::ProjectPackages({ { .name = "Physics" } }));
    EXPECT_EQ(TypeRegistry::Find("Rigidbody"), &Physics::Rigidbody::StaticType());
    EXPECT_EQ(TypeRegistry::FindInactive("Rigidbody"), nullptr);
    EXPECT_NE(TypeRegistry::FindEnum("MotionType"), nullptr);
    EXPECT_NE(GetLevel().GetSubsystem<Physics::PhysicsWorld>(), nullptr);
    EXPECT_EQ(TypeRegistry::Find("SpriteRenderer"), nullptr);
}

TEST_F(ActiveModuleTests, AssetsOfAMissingPackageAreLeftOutOfTheGame)
{
    ASSERT_TRUE(Core::FileSystem::WriteText(m_root / "Assets" / "Menu.screen.xml", "<Screen/>"));
    Open({});
    const Assets::AssetRecord* screen = Assets::AssetDatabase::Get().FindRecordByPath("Menu.screen.xml");
    ASSERT_NE(screen, nullptr);
    std::string cooked = screen->guid.ToString() + Assets::AssetDatabase::CookedExtension;
    std::filesystem::path output = Editor::GameBuilder::DefaultOutput(m_context);
    ASSERT_TRUE(Tests::Succeeded(Editor::GameBuilder::Build(m_context, output)));
    EXPECT_FALSE(std::filesystem::exists(output / "Cooked" / cooked));
    EXPECT_TRUE(WasLogged(Core::Text(Core::EngineText::PackageAssetsSkipped, "UI")));

    Open(Runtime::ProjectPackages({ { .name = "UI" } }));
    ASSERT_TRUE(Tests::Succeeded(Editor::GameBuilder::Build(m_context, output)));
    EXPECT_TRUE(std::filesystem::exists(output / "Cooked" / cooked));
}

TEST_F(ActiveModuleTests, ComponentsOfAMissingPackageKeepTheirValues)
{
    Open(Runtime::ProjectPackages({ { .name = "Physics" } }));
    Level::LevelObject* ball = *GetLevel().CreateObject(Level::LevelObject::StaticType());
    Core::Guid id = ball->GetId();
    (*ball->AddComponent<Physics::Collider>())->SetShape(Physics::ColliderShape::Sphere);
    GetLevel().GetDefaultCollection()->SetDirty(true);
    ASSERT_TRUE(m_context.GetLevelService().SaveLevel());

    Open({});
    ball = GetLevel().FindObject(id);
    ASSERT_NE(ball, nullptr);
    EXPECT_NE(ball->GetComponent<Level::MissingComponent>(), nullptr);
    EXPECT_TRUE(WasLogged(Core::Text(Core::EngineText::MissingTypePackage, "Collider", "Physics")));
    ball->SetName("Renamed");
    GetLevel().GetDefaultCollection()->SetDirty(true);
    ASSERT_TRUE(m_context.GetLevelService().SaveLevel());

    Open(Runtime::ProjectPackages({ { .name = "Physics" } }));
    ball = GetLevel().FindObject(id);
    ASSERT_NE(ball, nullptr);
    EXPECT_EQ(ball->GetName(), "Renamed");
    ASSERT_NE(ball->GetComponent<Physics::Collider>(), nullptr);
    EXPECT_EQ(ball->GetComponent<Physics::Collider>()->GetShape(), Physics::ColliderShape::Sphere);
}
