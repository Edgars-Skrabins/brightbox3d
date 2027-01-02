#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Framework/Camera.h"
#include "Level/Level.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/Light.h"
#include "Rendering/MeshRenderer.h"
#include "Rendering/Renderer.h"
#include "Rendering/TextureCapture.h"
#include "Runtime/ProjectProfile.h"
#include "Runtime/RenderContext.h"
#include "Serialization/ObjectSerializer.h"
#include "SpritePicking.h"
#include "Sprites/SpriteAnimator.h"
#include "Sprites/SpriteRenderer.h"
#include "Tilemaps/Tilemap.h"

#include <gtest/gtest.h>
#include <stb_image_write.h>

#include <array>

using namespace DeimosForge;
using namespace DeimosForge::Rendering;
using namespace DeimosForge::Sprites;
using namespace DeimosForge::Tilemaps;
using DeimosForge::Level::LevelObject;

namespace
{
    constexpr uint32_t ViewSize = 200;
    constexpr float WorldSize = 10.0f;

    using Pixel = std::array<int, 3>;

    class SpriteRenderingTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_context = Tests::CreateTestRenderContext();
            ASSERT_NE(m_context, nullptr);
            m_root = Tests::MakeTempDirectory("Sprites");
            std::filesystem::create_directories(m_root / "Assets");
            Runtime::ProjectProfile::Apply(Runtime::ProjectKind::Game2D, { "Default", "Front" }, { 0, 1 });
            const uint8_t pixels[] = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 0 };
            stbi_write_png((m_root / "Assets" / "Colors.png").string().c_str(), 2, 2, 4, pixels, 8);
            Assets::AssetDatabase::Get().Open(m_root);
            SpriteSheet sheet;
            sheet.m_texture.guid = Assets::AssetDatabase::Get().FindRecordByPath("Colors.png")->guid;
            sheet.m_slicing = SpriteSlicing::Grid;
            sheet.m_cellSize = { 1.0f, 1.0f };
            sheet.m_pixelsPerUnit = 0.5f;
            m_sheet.guid = Save(sheet, "Colors.spritesheet");
            TileSet tileSet;
            tileSet.m_sheet = m_sheet;
            tileSet.ToggleSolid(1);
            m_tileSet.guid = Save(tileSet, "Tiles.tileset");
            RHI::TextureDesc desc;
            desc.width = ViewSize;
            desc.height = ViewSize;
            desc.format = RHI::Format::RGBA8Unorm;
            desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
            m_output = m_context->GetDevice().CreateTexture(desc);
            m_camera = *m_level.CreateObject<Framework::Camera>();
            m_camera->ConfigureFor2D();
            m_camera->SetOrthographicSize(WorldSize);
            m_camera->GetTransform().SetLocalPosition({ 0.0f, 0.0f, Framework::Camera::Default2DDepth });
        }

        void TearDown() override
        {
            Runtime::ProjectProfile::Apply(Runtime::ProjectKind::Game3D, {}, {});
            Assets::AssetDatabase::Get().Close();
            m_output.reset();
            m_context.reset();
            std::error_code ignored;
            std::filesystem::remove_all(m_root, ignored);
        }

        Core::Guid Save(const Assets::Asset& asset, const std::string& path)
        {
            Serialization::JsonDocument document;
            Serialization::SerializeProperties(asset, document, document.GetAllocator());
            return Assets::AssetDatabase::Get().CreateJsonAsset(path, document);
        }

        SpriteRenderer& AddSprite(const Math::Vector3& position, int32_t frame)
        {
            LevelObject* object = *m_level.CreateObject(LevelObject::StaticType());
            object->GetTransform().SetLocalPosition(position);
            SpriteRenderer& sprite = **object->AddComponent<SpriteRenderer>();
            sprite.SetSheet(m_sheet);
            sprite.SetFrame(frame);
            return sprite;
        }

        void Render(const char* name)
        {
            RenderView view = m_camera->BuildRenderView(ViewSize, ViewSize, 7);
            RHI::Device& device = m_context->GetDevice();
            RHI::CommandList& commands = device.BeginFrame();
            m_context->GetRenderer().Render(commands, &m_level, view, m_output.get());
            device.EndFrame({});
            ASSERT_TRUE(ReadbackRGBA(device, *m_output, m_pixels));
            SavePng(device, *m_output, Tests::TestOutputPath(name));
        }

        Pixel At(float x, float y) const
        {
            size_t column = static_cast<size_t>((x / WorldSize + 0.5f) * ViewSize);
            size_t row = static_cast<size_t>((0.5f - y / WorldSize) * ViewSize);
            size_t index = (row * ViewSize + column) * 4;
            return { m_pixels[index], m_pixels[index + 1], m_pixels[index + 2] };
        }

        std::filesystem::path m_root;
        std::unique_ptr<Runtime::RenderContext> m_context;
        std::unique_ptr<RHI::Texture> m_output;
        Level::Level m_level;
        Framework::Camera* m_camera = nullptr;
        Assets::AssetReference<SpriteSheet> m_sheet;
        Assets::AssetReference<TileSet> m_tileSet;
        std::vector<uint8_t> m_pixels;
    };

    constexpr Pixel Red{ 255, 0, 0 };
    constexpr Pixel Green{ 0, 255, 0 };
    constexpr Pixel Blue{ 0, 0, 255 };
}

TEST_F(SpriteRenderingTests, UnlitSpritesKeepTheirExactColors)
{
    AddSprite({ -3.0f, 3.0f, 0.0f }, 0);
    AddSprite({ 3.0f, 3.0f, 0.0f }, 1);
    AddSprite({ -3.0f, -3.0f, 0.0f }, 2);
    AddSprite({ 3.0f, -3.0f, 0.0f }, 3);
    ASSERT_NO_FATAL_FAILURE(Render("Sprites_Colors.png"));
    EXPECT_EQ(At(-3.0f, 3.0f), Red);
    EXPECT_EQ(At(3.0f, 3.0f), Green);
    EXPECT_EQ(At(-3.0f, -3.0f), Blue);
    EXPECT_EQ(At(3.0f, -3.0f), At(0.0f, 0.0f));
    EXPECT_EQ(At(-3.9f, 3.9f), Red);
    EXPECT_EQ(At(-4.1f, 3.0f), At(0.0f, 0.0f));
}

TEST_F(SpriteRenderingTests, SortsByLayerThenOrderThenDepth)
{
    AddSprite({ 0.0f, 0.0f, -1.0f }, 0).SetSortingLayer(0);
    AddSprite({ 0.0f, 0.0f, 5.0f }, 1).SetSortingLayer(1);
    AddSprite({ 3.0f, 0.0f, -1.0f }, 0);
    AddSprite({ 3.0f, 0.0f, 5.0f }, 2).SetOrderInLayer(4);
    AddSprite({ -3.0f, 0.0f, -1.0f }, 1);
    AddSprite({ -3.0f, 0.0f, 5.0f }, 0);
    ASSERT_NO_FATAL_FAILURE(Render("Sprites_Sorting.png"));
    EXPECT_EQ(At(0.0f, 0.0f), Green);
    EXPECT_EQ(At(3.0f, 0.0f), Blue);
    EXPECT_EQ(At(-3.0f, 0.0f), Green);
    Editor::PickResult hit = Editor::PickSprite(m_level, { { 3.0f, 0.0f, -10.0f }, { 0.0f, 0.0f, 1.0f } });
    ASSERT_NE(hit.object, nullptr);
    EXPECT_EQ(hit.object->GetComponent<SpriteRenderer>()->GetOrderInLayer(), 4);
}

TEST_F(SpriteRenderingTests, PickingIgnoresTransparentPixels)
{
    AddSprite({ 0.0f, 0.0f, 0.0f }, 3);
    EXPECT_EQ(Editor::PickSprite(m_level, { { 0.0f, 0.0f, -10.0f }, { 0.0f, 0.0f, 1.0f } }).object, nullptr);
}

TEST_F(SpriteRenderingTests, FlipMirrorsAnUnevenSprite)
{
    SpriteRenderer& sprite = AddSprite({ 0.0f, 0.0f, 0.0f }, 0);
    SpriteSheet whole;
    whole.m_texture.guid = Assets::AssetDatabase::Get().FindRecordByPath("Colors.png")->guid;
    whole.m_pixelsPerUnit = 0.5f;
    Assets::AssetReference<SpriteSheet> reference;
    reference.guid = Save(whole, "Whole.spritesheet");
    sprite.SetSheet(reference);
    ASSERT_NO_FATAL_FAILURE(Render("Sprites_Whole.png"));
    EXPECT_EQ(At(-1.0f, 1.0f), Red);
    EXPECT_EQ(At(1.0f, 1.0f), Green);
    sprite.SetFlipX(true);
    ASSERT_NO_FATAL_FAILURE(Render("Sprites_Flipped.png"));
    EXPECT_EQ(At(-1.0f, 1.0f), Green);
    EXPECT_EQ(At(1.0f, 1.0f), Red);
}

TEST_F(SpriteRenderingTests, LitSpritesReactToPointLights)
{
    AddSprite({ -3.0f, 0.0f, 0.0f }, 0).SetLit(true);
    AddSprite({ 3.0f, 0.0f, 0.0f }, 0).SetLit(true);
    LevelObject* lamp = *m_level.CreateObject(LevelObject::StaticType());
    lamp->GetTransform().SetLocalPosition({ -3.0f, 0.0f, -1.0f });
    Light& light = **lamp->AddComponent<Light>();
    light.SetLightType(LightType::Point);
    light.SetIntensity(6.0f);
    light.SetRange(4.0f);
    ASSERT_NO_FATAL_FAILURE(Render("Sprites_Lit.png"));
    EXPECT_GT(At(-3.0f, 0.0f)[0], At(3.0f, 0.0f)[0] + 60);
    EXPECT_GT(At(3.0f, 0.0f)[0], 10);
}

TEST_F(SpriteRenderingTests, TilemapsDrawAndUpdateAfterPainting)
{
    LevelObject* object = *m_level.CreateObject(LevelObject::StaticType());
    Tilemap& tilemap = **object->AddComponent<Tilemap>();
    tilemap.SetTileSet(m_tileSet);
    tilemap.SetTile({ 0, 0 }, 0);
    tilemap.SetTile({ -1, -1 }, 1);
    ASSERT_NO_FATAL_FAILURE(Render("Tilemap.png"));
    EXPECT_EQ(At(0.5f, 0.5f), Red);
    EXPECT_EQ(At(-0.5f, -0.5f), Green);
    EXPECT_EQ(At(0.5f, -0.5f), At(4.0f, 4.0f));
    tilemap.SetTile({ 0, 0 }, 2);
    ASSERT_NO_FATAL_FAILURE(Render("Tilemap_Painted.png"));
    EXPECT_EQ(At(0.5f, 0.5f), Blue);
    EXPECT_EQ(tilemap.BuildBoxes().size(), 1u);
    Editor::PickResult hit = Editor::PickSprite(m_level, { { 0.5f, 0.5f, -10.0f }, { 0.0f, 0.0f, 1.0f } });
    EXPECT_EQ(hit.object, object);
    EXPECT_EQ(Editor::PickSprite(m_level, { { 2.5f, 0.5f, -10.0f }, { 0.0f, 0.0f, 1.0f } }).object, nullptr);
}

TEST_F(SpriteRenderingTests, OnlyVisibleTileChunksAreDrawn)
{
    Tilemap& tilemap = **(*m_level.CreateObject(LevelObject::StaticType()))->AddComponent<Tilemap>();
    tilemap.SetTileSet(m_tileSet);
    tilemap.SetTile({ 0, 0 }, 0);
    ASSERT_NO_FATAL_FAILURE(Render("Tilemap_Near.png"));
    uint32_t drawCalls = m_context->GetRenderer().GetStatistics().drawCalls;
    for (int32_t index = 2; index < 200; ++index)
    {
        tilemap.SetTile({ index * TileChunkSize, 0 }, 1);
    }
    ASSERT_NO_FATAL_FAILURE(Render("Tilemap_Far.png"));
    EXPECT_EQ(m_context->GetRenderer().GetStatistics().drawCalls, drawCalls);
}

TEST_F(SpriteRenderingTests, OrthographicMeshesKeepTheirSizeAtAnyDistance)
{
    for (float x : { -3.0f, 3.0f })
    {
        LevelObject* object = *m_level.CreateObject(LevelObject::StaticType());
        object->GetTransform().SetLocalPosition({ x, 0.0f, x * 2.0f });
        object->GetTransform().SetLocalScale({ 2.0f, 2.0f, 2.0f });
        (*object->AddComponent<MeshRenderer>())->SetModel(Assets::AssetReference<Geometry::ModelAsset>(BuiltinAssets::Cube()));
    }
    ASSERT_NO_FATAL_FAILURE(Render("Orthographic_Meshes.png"));
    Pixel background = At(0.0f, 4.0f);
    for (float x : { -3.0f, 3.0f })
    {
        EXPECT_NE(At(x + 0.9f, 0.9f), background);
        EXPECT_EQ(At(x + 1.1f, 0.0f), background);
        EXPECT_EQ(At(x, 1.1f), background);
    }
}

TEST_F(SpriteRenderingTests, ManySpritesUseFewDrawCalls)
{
    for (int index = 0; index < 3000; ++index)
    {
        AddSprite({ static_cast<float>(index % 100) * 0.1f - 5.0f, static_cast<float>(index / 100) * 0.3f - 4.5f, 0.0f }, index % 3);
    }
    ASSERT_NO_FATAL_FAILURE(Render("Sprites_Many.png"));
    EXPECT_LE(m_context->GetRenderer().GetStatistics().drawCalls, 10u);
}

TEST_F(SpriteRenderingTests, AnimatorPlaysAndReportsTheEnd)
{
    SpriteAnimation animation;
    animation.m_sheet = m_sheet;
    animation.m_playback = SpritePlayback::Once;
    animation.m_framesPerSecond = 10.0f;
    animation.m_frames = { 1, 2 };
    Assets::AssetReference<SpriteAnimation> reference;
    reference.guid = Save(animation, "Once.spriteanimation");
    SpriteRenderer& sprite = AddSprite({}, 0);
    SpriteAnimator& animator = **sprite.GetOwner()->AddComponent<SpriteAnimator>();
    int finished = 0;
    animator.OnFinished.Subscribe([&] { ++finished; });
    m_level.BeginPlay();
    animator.Play(reference);
    EXPECT_EQ(sprite.GetFrame(), 1);
    m_level.Update(0.12f);
    EXPECT_EQ(sprite.GetFrame(), 2);
    EXPECT_TRUE(animator.IsPlaying());
    m_level.Update(0.12f);
    m_level.Update(0.12f);
    EXPECT_EQ(finished, 1);
    EXPECT_FALSE(animator.IsPlaying());
}
