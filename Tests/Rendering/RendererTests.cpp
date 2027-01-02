#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Core/Log.h"
#include "Level/Level.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/DebugDraw.h"
#include "Rendering/Light.h"
#include "Rendering/MaterialAsset.h"
#include "Rendering/MeshRenderer.h"
#include "Rendering/Renderer.h"
#include "Rendering/TextureCapture.h"
#include "Runtime/RenderContext.h"
#include "Serialization/ObjectSerializer.h"

#include <gtest/gtest.h>
#include <stb_image_write.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <utility>

using namespace DeimosForge;
using namespace DeimosForge::Geometry;
using namespace DeimosForge::Rendering;

namespace
{
    Level::LevelObject* AddMesh(Level::Level& level, const Core::Guid& model, const Math::Vector3& position, const Math::Vector3& scale)
    {
        Level::LevelObject* object = *level.CreateObject(Level::LevelObject::StaticType());
        object->GetTransform().SetLocalPosition(position);
        object->GetTransform().SetLocalScale(scale);
        auto* renderer = *object->AddComponent<MeshRenderer>();
        renderer->SetModel(Assets::AssetReference<ModelAsset>(model));
        return object;
    }

    void AddLight(Level::Level& level, LightType type, const Math::Vector3& position, const Math::Vector3& angles)
    {
        Level::LevelObject* object = *level.CreateObject(Level::LevelObject::StaticType());
        object->GetTransform().SetLocalPosition(position);
        object->GetTransform().SetLocalEulerAngles(angles);
        Light* light = *object->AddComponent<Light>();
        light->SetLightType(type);
        light->SetIntensity(3.0f);
    }

    class SceneImageTests : public ::testing::Test
    {
    protected:
        static constexpr uint32_t Width = 320;
        static constexpr uint32_t Height = 180;

        void SetUp() override
        {
            CreateContext();
            m_view.id = 1;
            m_view.width = Width;
            m_view.height = Height;
            m_view.projection = Math::Matrix4::PerspectiveFovLH(m_view.verticalFov * Math::DegreesToRadians, static_cast<float>(Width) / Height, m_view.nearPlane, m_view.farPlane);
            m_view.showGrid = false;
            m_view.post.antiAliasing = AntiAliasing::None;
        }

        void CreateContext()
        {
            m_output.reset();
            m_context.reset();
            m_context = Tests::CreateTestRenderContext();
            ASSERT_NE(m_context, nullptr);
            RHI::TextureDesc desc;
            desc.width = Width;
            desc.height = Height;
            desc.format = RHI::Format::RGBA8Unorm;
            desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
            m_output = m_context->GetDevice().CreateTexture(desc);
        }

        void LookFrom(const Math::Vector3& position, const Math::Vector3& target)
        {
            m_view.position = position;
            m_view.view = Math::Matrix4::LookAtLH(position, target, Math::Vector3::Up());
        }

        std::vector<uint8_t> Render(Level::Level& level, const std::string& name)
        {
            RHI::Device& device = m_context->GetDevice();
            for (int frame = 0; frame < 2; ++frame)
            {
                RHI::CommandList& commands = device.BeginFrame();
                m_context->GetRenderer().Render(commands, &level, m_view, m_output.get());
                device.EndFrame({});
            }
            std::vector<uint8_t> pixels;
            EXPECT_TRUE(ReadbackRGBA(device, *m_output, pixels));
            SavePng(device, *m_output, Tests::TestOutputPath("DeimosForge_" + name + ".png"));
            return pixels;
        }

        static Core::Guid OpenProjectWithNormalMap(const std::string& name)
        {
            std::filesystem::path root = Tests::MakeTempDirectory(name);
            std::filesystem::create_directories(root / "Assets");
            const uint8_t slanted[] = { 200, 180, 220, 255 };
            stbi_write_png((root / "Assets" / "Slanted.png").string().c_str(), 1, 1, 4, slanted, 4);
            Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
            EXPECT_TRUE(database.Open(root));
            return database.FindRecordByPath("Slanted.png")->guid;
        }

        static Core::Guid CreateMaterial(const std::string& name, const std::function<void(MaterialAsset&)>& change)
        {
            MaterialAsset material;
            change(material);
            Serialization::JsonDocument document;
            Serialization::SerializeProperties(material, document, document.GetAllocator());
            return Assets::AssetDatabase::Get().CreateJsonAsset(name + ".material", document);
        }

        static std::vector<uint8_t> Flipped(const std::vector<uint8_t>& pixels)
        {
            std::vector<uint8_t> flipped(pixels.size());
            for (size_t pixel = 0; pixel < pixels.size() / 4; ++pixel)
            {
                size_t source = pixel - pixel % Width + (Width - 1 - pixel % Width);
                std::copy_n(pixels.begin() + source * 4, 4, flipped.begin() + pixel * 4);
            }
            return flipped;
        }

        static int CountDifferentPixels(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b)
        {
            constexpr int VisibleDifference = 30;
            int count = 0;
            for (size_t index = 0; index < a.size(); index += 4)
            {
                int difference = std::abs(a[index] - b[index]) + std::abs(a[index + 1] - b[index + 1]) + std::abs(a[index + 2] - b[index + 2]);
                count += difference > VisibleDifference ? 1 : 0;
            }
            return count;
        }

        std::unique_ptr<Runtime::RenderContext> m_context;
        std::unique_ptr<RHI::Texture> m_output;
        RenderView m_view;
    };
}

TEST_F(SceneImageTests, SunShadowsDoNotDependOnWhatWasDrawnBefore)
{
    Level::Level sunny;
    AddMesh(sunny, BuiltinAssets::Plane(), { 0, 0, 0 }, { 4, 1, 4 });
    AddMesh(sunny, BuiltinAssets::Cube(), { 0, 150, -100 }, { 3, 300, 3 });
    AddLight(sunny, LightType::Directional, {}, { 50, 0, 0 });
    Level::Level lamp;
    AddMesh(lamp, BuiltinAssets::Plane(), { 0, 0, 0 }, { 4, 1, 4 });
    AddLight(lamp, LightType::Spot, { 0, 3, 0 }, { 90, 0, 0 });
    LookFrom({ 0, 6, -12 }, { 0, 0, 0 });

    std::vector<uint8_t> first = Render(sunny, "SunFirst");
    CreateContext();
    Render(lamp, "Lamp");
    EXPECT_LT(CountDifferentPixels(first, Render(sunny, "SunAfterLamp")), 50);
}

TEST_F(SceneImageTests, ObjectsHighAboveTheViewCastSunShadows)
{
    LookFrom({ 0, 6, -12 }, { 0, 0, 0 });
    auto render = [&](float height)
    {
        Level::Level level;
        AddMesh(level, BuiltinAssets::Plane(), { 0, 0, 0 }, { 4, 1, 4 });
        AddMesh(level, BuiltinAssets::Cube(), { 0, height, 0 }, { 6, 1, 6 });
        AddLight(level, LightType::Directional, {}, { 90, 0, 0 });
        return Render(level, "SlabAt" + std::to_string(static_cast<int>(height)));
    };
    std::vector<uint8_t> low = render(50.0f);
    size_t center = (Height / 2 * Width + Width / 2) * 4;
    size_t corner = ((Height - 1) * Width) * 4;
    EXPECT_LT(low[center], low[corner] / 2);
    EXPECT_LT(CountDifferentPixels(low, render(130.0f)), 50);
    EXPECT_LT(CountDifferentPixels(low, render(900.0f)), 50);
}

TEST_F(SceneImageTests, EditorLinesAreDrawnOnlyInEditorViews)
{
    Level::Level level;
    LookFrom({ 0, 0, -5 }, { 0, 0, 0 });
    DebugDraw::Clear();
    std::vector<uint8_t> empty = Render(level, "NoLines");
    {
        EditorLineScope scope;
        DebugDraw::Box({}, { 1, 1, 1 }, Math::Color::Black());
        DebugDraw::WireBox(Math::Matrix4::Identity(), { 2, 1, 1 }, Math::Color::Black(), 0.0f, DepthTest::Off);
    }
    EXPECT_EQ(CountDifferentPixels(empty, Render(level, "EditorLinesInGameView")), 0);
    m_view.isEditorView = true;
    EXPECT_GT(CountDifferentPixels(empty, Render(level, "EditorLinesInEditorView")), 0);

    DebugDraw::Clear();
    DebugDraw::Box({}, { 1, 1, 1 }, Math::Color::Black());
    EXPECT_GT(CountDifferentPixels(empty, Render(level, "GameLinesInEditorView")), 0);
    m_view.isEditorView = false;
    EXPECT_GT(CountDifferentPixels(empty, Render(level, "GameLinesInGameView")), 0);
    DebugDraw::Clear();
}

TEST_F(SceneImageTests, MirroredObjectsLookLikeTheirReflection)
{
    Core::Guid normalMap = OpenProjectWithNormalMap("Mirrored");
    const std::pair<const char*, Core::Guid> materials[] = {
        { "SingleSided", CreateMaterial("SingleSided", [](MaterialAsset&) {}) },
        { "DoubleSided", CreateMaterial("DoubleSided", [](MaterialAsset& material) { material.m_doubleSided = true; }) },
        { "Transparent", CreateMaterial("Transparent", [](MaterialAsset& material) { material.m_blendMode = BlendMode::Transparent; }) },
        { "NormalMapped", CreateMaterial("NormalMapped", [&](MaterialAsset& material) { material.m_normalMap.guid = normalMap; }) }
    };
    LookFrom({ 0, 3, -7 }, { 0, 0.5f, 0 });
    m_view.post.ssao = false;
    for (const auto& [name, material] : materials)
    {
        auto render = [&, guid = material](float side, const std::string& image)
        {
            Level::Level level;
            AddMesh(level, BuiltinAssets::Plane(), { 0, 0, 0 }, { 2, 1, 2 });
            Level::LevelObject* cube = AddMesh(level, BuiltinAssets::Cube(), { 0, 1.2f, 0 }, { 2.0f * side, 2, 2 });
            cube->GetTransform().SetLocalEulerAngles({ 0, 25.0f * side, 0 });
            cube->GetComponent<MeshRenderer>()->SetMaterial(0, Assets::AssetReference<MaterialAsset>(guid));
            AddLight(level, LightType::Directional, {}, { 50, -30.0f * side, 0 });
            return Render(level, image);
        };
        std::vector<uint8_t> original = render(1.0f, std::string("Original") + name);
        std::vector<uint8_t> mirrored = render(-1.0f, std::string("Mirrored") + name);
        EXPECT_LT(CountDifferentPixels(original, Flipped(mirrored)), 150) << name;
    }
    Assets::AssetDatabase::Get().Close();
}

TEST_F(SceneImageTests, BumpsSeenFromBehindAreLitFromTheSideOfTheLight)
{
    Core::Guid normalMap = OpenProjectWithNormalMap("BackFaces");
    Core::Guid material = CreateMaterial("Bumps", [&](MaterialAsset& asset)
    {
        asset.m_doubleSided = true;
        asset.m_normalMap.guid = normalMap;
    });
    m_view.post.ssao = false;
    m_view.shadows.enabled = false;
    m_view.environment.ambientDiffuse = 0.0f;
    m_view.environment.ambientSpecular = 0.0f;
    auto brightness = [&](const Math::Vector3& camera, const Math::Vector3& sunAngles, const std::string& image)
    {
        Level::Level level;
        AddMesh(level, BuiltinAssets::Plane(), { 0, 0, 0 }, { 2, 1, 2 })->GetComponent<MeshRenderer>()->SetMaterial(0, Assets::AssetReference<MaterialAsset>(material));
        AddLight(level, LightType::Directional, {}, sunAngles);
        LookFrom(camera, { 0, 0, 0 });
        std::vector<uint8_t> pixels = Render(level, image);
        size_t center = (Height / 2 * Width + Width / 2) * 4;
        return pixels[center] + pixels[center + 1] + pixels[center + 2];
    };
    int front = brightness({ 2, 4, -3 }, { 50, -30, 0 }, "BumpsFromTheFront");
    int back = brightness({ -2, -4, 3 }, { -50, 150, 0 }, "BumpsFromBehind");
    EXPECT_GT(front, 100);
    EXPECT_NEAR(back, front, 3);
    Assets::AssetDatabase::Get().Close();
}

TEST(RendererTests, RendersLitSceneWithShadows)
{
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RHI::Device& device = context->GetDevice();
    Renderer& renderer = context->GetRenderer();

    Level::Level level;
    AddMesh(level, BuiltinAssets::Plane(), { 0, 0, 0 }, { 2, 1, 2 });
    AddMesh(level, BuiltinAssets::Cube(), { -1.5f, 0.5f, 0 }, { 1, 1, 1 });
    AddMesh(level, BuiltinAssets::Sphere(), { 1.0f, 0.75f, 0.5f }, { 1.5f, 1.5f, 1.5f });
    AddMesh(level, BuiltinAssets::Capsule(), { 0.0f, 1.0f, 2.5f }, { 1, 1, 1 });

    Level::LevelObject* sun = *level.CreateObject(Level::LevelObject::StaticType());
    sun->GetTransform().SetLocalEulerAngles({ 50.0f, -30.0f, 0.0f });
    auto* sunLight = *sun->AddComponent<Light>();
    sunLight->SetLightType(LightType::Directional);
    sunLight->SetIntensity(3.0f);

    Level::LevelObject* lamp = *level.CreateObject(Level::LevelObject::StaticType());
    lamp->GetTransform().SetLocalPosition({ 2.5f, 1.5f, -1.5f });
    auto* lampLight = *lamp->AddComponent<Light>();
    lampLight->SetLightType(LightType::Point);
    lampLight->SetColor({ 1.0f, 0.4f, 0.1f, 1.0f });
    lampLight->SetIntensity(8.0f);
    lampLight->SetRange(6.0f);

    RenderView view;
    view.id = 1;
    view.width = 640;
    view.height = 360;
    view.position = { 0.0f, 3.0f, -7.0f };
    view.view = Math::Matrix4::LookAtLH(view.position, { 0, 0.5f, 0 }, Math::Vector3::Up());
    view.projection = Math::Matrix4::PerspectiveFovLH(view.verticalFov * Math::DegreesToRadians, 640.0f / 360.0f, view.nearPlane, view.farPlane);
    view.showGrid = false;

    RHI::TextureDesc outputDesc;
    outputDesc.width = 640;
    outputDesc.height = 360;
    outputDesc.format = RHI::Format::RGBA8Unorm;
    outputDesc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
    auto output = device.CreateTexture(outputDesc);

    for (int frame = 0; frame < 2; ++frame)
    {
        RHI::CommandList& commands = device.BeginFrame();
        renderer.Render(commands, &level, view, output.get());
        device.EndFrame({});
    }

    EXPECT_EQ(renderer.GetStatistics().drawCalls, 4u);
    EXPECT_EQ(renderer.GetStatistics().lights, 2u);
    EXPECT_GT(renderer.GetStatistics().shadowCasters, 0u);

    std::vector<uint8_t> pixels;
    if (std::getenv("DEIMOS_NO_SHADOWS") || std::getenv("DEIMOS_DEBUG_MODE"))
    {
        view.shadows.enabled = std::getenv("DEIMOS_NO_SHADOWS") == nullptr;
        if (const char* mode = std::getenv("DEIMOS_DEBUG_MODE"))
        {
            view.debugMode = static_cast<RenderDebugMode>(std::atoi(mode));
        }
        RHI::CommandList& commands = device.BeginFrame();
        renderer.Render(commands, &level, view, output.get());
        device.EndFrame({});
    }
    ASSERT_TRUE(Rendering::ReadbackRGBA(device, *output, pixels));
    Rendering::SavePng(device, *output, Tests::TestOutputPath(std::getenv("DEIMOS_DEBUG_MODE") ? "DeimosForge_RendererTestDebug.png" : (std::getenv("DEIMOS_NO_SHADOWS") ? "DeimosForge_RendererTestNoShadows.png" : "DeimosForge_RendererTest.png")));

    auto pixel = [&](int x, int y)
    {
        size_t index = (static_cast<size_t>(y) * 640 + x) * 4;
        return std::array<int, 3>{ pixels[index], pixels[index + 1], pixels[index + 2] };
    };
    auto sky = pixel(320, 5);
    EXPECT_GT(sky[2], sky[0]);
    auto ground = pixel(320, 330);
    EXPECT_GT(ground[0] + ground[1] + ground[2], 60);
}

TEST(RendererTests, PostProcessingAndAntiAliasingModes)
{
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RHI::Device& device = context->GetDevice();
    Renderer& renderer = context->GetRenderer();

    Level::Level level;
    AddMesh(level, BuiltinAssets::Plane(), { 0, 0, 0 }, { 2, 1, 2 });
    for (int i = 0; i < 5; ++i)
    {
        AddMesh(level, BuiltinAssets::Cube(), { -3.0f + i * 1.5f, 0.5f, static_cast<float>(i % 2) }, { 1, 1 + i * 0.3f, 1 });
    }
    Level::LevelObject* glow = AddMesh(level, BuiltinAssets::Sphere(), { 0.0f, 2.2f, 1.5f }, { 0.8f, 0.8f, 0.8f });
    (void)glow;
    Level::LevelObject* sun = *level.CreateObject(Level::LevelObject::StaticType());
    sun->GetTransform().SetLocalEulerAngles({ 40.0f, 30.0f, 0.0f });
    auto* light = *sun->AddComponent<Light>();
    light->SetLightType(LightType::Directional);
    light->SetIntensity(3.0f);
    Level::LevelObject* lamp = *level.CreateObject(Level::LevelObject::StaticType());
    lamp->GetTransform().SetLocalPosition({ 0.0f, 2.2f, 0.4f });
    auto* lampLight = *lamp->AddComponent<Light>();
    lampLight->SetColor({ 0.3f, 0.6f, 1.0f, 1.0f });
    lampLight->SetIntensity(60.0f);
    lampLight->SetRange(5.0f);

    RHI::TextureDesc outputDesc;
    outputDesc.width = 480;
    outputDesc.height = 270;
    outputDesc.format = RHI::Format::RGBA8Unorm;
    outputDesc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
    auto output = device.CreateTexture(outputDesc);

    int errorsBefore = Core::Log::Count(Core::LogLevel::Error, Core::LogSource::Engine);
    const char* names[] = { "None", "FXAA", "SMAA", "TAA" };
    for (int mode = 0; mode < 4; ++mode)
    {
        RenderView view;
        view.id = 100 + static_cast<uint64_t>(mode);
        view.width = 480;
        view.height = 270;
        view.position = { 0.0f, 3.0f, -6.0f };
        view.view = Math::Matrix4::LookAtLH(view.position, { 0, 0.8f, 0 }, Math::Vector3::Up());
        view.projection = Math::Matrix4::PerspectiveFovLH(view.verticalFov * Math::DegreesToRadians, 480.0f / 270.0f, view.nearPlane, view.farPlane);
        view.post.antiAliasing = static_cast<AntiAliasing>(mode);
        view.post.autoExposure = mode == 3;
        view.post.bloomIntensity = 0.08f;
        view.post.ssao = true;
        view.post.vignetteIntensity = 0.3f;
        for (int frame = 0; frame < (mode == 3 ? 12 : 1); ++frame)
        {
            RHI::CommandList& commands = device.BeginFrame();
            renderer.Render(commands, &level, view, output.get());
            device.EndFrame({});
        }
        std::vector<uint8_t> pixels;
        ASSERT_TRUE(Rendering::ReadbackRGBA(device, *output, pixels));
        Rendering::SavePng(device, *output, Tests::TestOutputPath(std::string("DeimosForge_AA_") + names[mode] + ".png"));
        uint64_t sum = 0;
        for (size_t i = 0; i < pixels.size(); i += 4)
        {
            sum += pixels[i] + pixels[i + 1] + pixels[i + 2];
        }
        EXPECT_GT(sum / (pixels.size() / 4), 60u) << names[mode];
    }
    EXPECT_EQ(Core::Log::Count(Core::LogLevel::Error, Core::LogSource::Engine), errorsBefore);
}
