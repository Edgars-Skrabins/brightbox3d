#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "EditorCamera.h"
#include "EditorContext.h"
#include "Framework/Camera.h"
#include "ObjectBounds.h"
#include "Physics/Collider.h"
#include "Physics/Rigidbody.h"
#include "Rendering/TextureImportSettings.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/Project.h"
#include "Sprites/SpriteRenderer.h"
#include "TileBrush.h"
#include "Tilemaps/Tilemap.h"

#include <gtest/gtest.h>
#include <stb_image_write.h>

#include <filesystem>
#include <vector>

using namespace DeimosForge;
using DeimosForge::Level::LevelObject;

namespace
{
    constexpr int TextureWidth = 32;
    constexpr int TextureHeight = 16;

    class Project2DTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_root = Tests::MakeTempDirectory("Project2D");
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(m_root, "Flat", Runtime::ProjectKind::Game2D)));
            Core::Result<Runtime::ProjectPackages> packages = Runtime::ProjectPackages::Load(m_root);
            ASSERT_TRUE(Tests::Succeeded(packages));
            EXPECT_EQ(packages->GetAll(), (std::vector<Runtime::ProjectPackage>{ { .name = "Sprites" } }));
            ASSERT_TRUE(Tests::Succeeded(Runtime::EnginePackages::AllPackages().Save(m_root)));
            std::vector<uint8_t> pixels(TextureWidth * TextureHeight * 4, 255);
            stbi_write_png((m_root / "Assets" / "Box.png").string().c_str(), TextureWidth, TextureHeight, 4, pixels.data(), TextureWidth * 4);
            m_context = std::make_unique<Editor::EditorContext>();
            ASSERT_TRUE(Tests::Succeeded(m_context->GetProjectService().OpenProject(m_root)));
        }

        void TearDown() override
        {
            m_context.reset();
            Runtime::ProjectProfile::Apply(Runtime::ProjectKind::Game3D, {}, {});
            std::error_code ignored;
            std::filesystem::remove_all(m_root, ignored);
        }

        Level::Level& GetLevel() { return *m_context->GetLevelService().GetEditLevel(); }
        Core::Guid CreateSheet() { return m_context->GetAssetCreationService().CreateSpriteSheet(Assets::AssetDatabase::Get().FindRecordByPath("Box.png")->guid); }

        std::filesystem::path m_root;
        std::unique_ptr<Editor::EditorContext> m_context;
    };
}

TEST_F(Project2DTests, KindAndSortingLayersAreSaved)
{
    Runtime::Project& project = m_context->GetProjectService().GetProject();
    EXPECT_TRUE(project.Is2D());
    project.SetSortingLayers({ { 3, "Sky" }, { 0, "Default" } });
    ASSERT_TRUE(project.Save());
    Runtime::Project reopened;
    ASSERT_TRUE(Tests::Succeeded(reopened.Open(m_root)));
    EXPECT_TRUE(reopened.Is2D());
    ASSERT_EQ(reopened.GetSortingLayers().size(), 2u);
    EXPECT_EQ(reopened.GetSortingLayers().front().name, "Sky");
    EXPECT_EQ(reopened.GetSortingLayers().front().id, 3);
}

TEST_F(Project2DTests, StartsWithAFlatCameraAndNoLight)
{
    const Framework::Camera* camera = Framework::Camera::FindActive(GetLevel());
    ASSERT_NE(camera, nullptr);
    EXPECT_TRUE(camera->BuildRenderView(100, 100, 0).IsOrthographic());
    EXPECT_EQ(GetLevel().FindObjectsOfType<LevelObject>().size(), 1u);
}

TEST_F(Project2DTests, NewTexturesAndBodiesUse2DDefaults)
{
    EXPECT_EQ(Rendering::TextureImportSettings().filter, Rendering::TextureFilterMode::Point);
    LevelObject* object = *GetLevel().CreateObject(LevelObject::StaticType());
    EXPECT_EQ(object->AddComponent<Physics::Rigidbody>()->GetMotionPlane(), Physics::MotionPlane::XY);
}

TEST_F(Project2DTests, ClosingRestores3DDefaults)
{
    m_context->GetProjectService().CloseProject();
    EXPECT_NE(Rendering::TextureImportSettings().filter, Rendering::TextureFilterMode::Point);
    EXPECT_EQ(Physics::Rigidbody::GetDefaultMotionPlane(), Physics::MotionPlane::Free);
}

TEST_F(Project2DTests, CreatesSpritesFromTexturesWithUndo)
{
    LevelObject* sprite = m_context->GetObjectEditService().CreateSpriteObject(CreateSheet(), "Box", { 2.0f, 1.0f, 0.0f });
    ASSERT_NE(sprite, nullptr);
    Core::Guid id = sprite->GetId();
    Math::Bounds bounds = Editor::ObjectBounds::World(*sprite);
    EXPECT_NEAR(bounds.Center().x, 2.0f, 1e-4f);
    EXPECT_NEAR(bounds.Size().x, 2.0f * bounds.Size().y, 1e-4f);
    m_context->GetUndoService().Undo();
    EXPECT_EQ(GetLevel().FindObject(id), nullptr);
    m_context->GetUndoService().Redo();
    EXPECT_NE(GetLevel().FindObject(id), nullptr);
}

TEST_F(Project2DTests, PaintingCanBeUndone)
{
    LevelObject* object = m_context->GetObjectEditService().CreateTilemapObject("Tiles", {});
    ASSERT_NE(object, nullptr);
    Core::Guid id = object->GetId();
    Serialization::JsonDocument before;
    Editor::ObjectEditService::Snapshot(*object, before);
    Editor::TileBrush::Apply(*object->GetComponent<Tilemaps::Tilemap>(), Editor::TileBrush::Rectangle({ 0, 0 }, { 40, 2 }), 1);
    m_context->GetUndoService().RecordObjectChange(id, before, "Paint");
    m_context->GetUndoService().Undo();
    EXPECT_EQ(GetLevel().FindObject(id)->GetComponent<Tilemaps::Tilemap>()->GetTile({ 40, 2 }), Tilemaps::EmptyTile);
    m_context->GetUndoService().Redo();
    EXPECT_EQ(GetLevel().FindObject(id)->GetComponent<Tilemaps::Tilemap>()->GetTile({ 40, 2 }), 1);
}

TEST(EditorCameraTests, FlatViewLooksAlongZAndFocuses)
{
    Editor::EditorCamera camera;
    camera.SetMode(Editor::EditorCameraMode::Flat);
    camera.SetFlatView({ 3.0f, -2.0f }, 10.0f);
    EXPECT_NEAR(camera.GetForward().z, 1.0f, 1e-5f);
    EXPECT_NEAR(camera.GetPosition().x, 3.0f, 1e-5f);
    Math::Matrix4 viewProjection = camera.GetViewMatrix() * camera.GetProjectionMatrix(2.0f);
    Math::Vector3 corner = viewProjection.TransformPoint({ 13.0f, 3.0f, 0.0f });
    EXPECT_NEAR(corner.x, 1.0f, 1e-4f);
    EXPECT_NEAR(corner.y, 1.0f, 1e-4f);
    camera.SetFlatView({ 0.0f, 0.0f }, -5.0f);
    EXPECT_GT(camera.GetOrthographicSize(), 0.0f);
}

TEST(ProjectKindTests, OldProjectsOpenAs3D)
{
    Runtime::Project project;
    ASSERT_TRUE(Tests::Succeeded(project.Open(std::filesystem::path(DEIMOS_SAMPLES_DIR) / "ArenaDemo")));
    EXPECT_FALSE(project.Is2D());
}
