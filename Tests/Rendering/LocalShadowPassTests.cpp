#include "Common/TestUtilities.h"
#include "Level/Level.h"
#include "Math/MathUtils.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/Light.h"
#include "Rendering/LocalShadowPass.h"
#include "Rendering/MeshRenderer.h"
#include "Rendering/RenderConstants.h"
#include "Rendering/Renderer.h"
#include "Rendering/ShadowViewContents.h"
#include "Rendering/TextureCapture.h"
#include "Runtime/RenderContext.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace DeimosForge;
using namespace DeimosForge::Rendering;

namespace
{
    constexpr uint32_t OutputWidth = 320;
    constexpr uint32_t OutputHeight = 180;
    constexpr int OpenTolerance = 3;
    constexpr float ShadowedRatio = 0.8f;
    constexpr uint32_t PointLightViews = 6;

    class LocalShadowPassTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_context = Tests::CreateTestRenderContext();
            ASSERT_NE(m_context, nullptr);
            RHI::TextureDesc desc;
            desc.width = OutputWidth;
            desc.height = OutputHeight;
            desc.format = RHI::Format::RGBA8Unorm;
            desc.usage = RHI::TextureUsageRenderTarget | RHI::TextureUsageSampled;
            m_output = m_context->GetDevice().CreateTexture(desc);

            AddMesh(BuiltinAssets::Plane(), { 0.0f, 0.0f, 0.0f }, { 2.0f, 1.0f, 2.0f });
            m_cube = &AddMesh(BuiltinAssets::Cube(), { 0.0f, 0.5f, 0.0f }, { 1.0f, 1.0f, 1.0f });

            m_view.id = 1;
            m_view.width = OutputWidth;
            m_view.height = OutputHeight;
            m_view.position = { 0.0f, 3.0f, -7.0f };
            m_view.view = Math::Matrix4::LookAtLH(m_view.position, { 0.0f, 0.5f, 0.0f }, Math::Vector3::Up());
            m_view.projection = Math::Matrix4::PerspectiveFovLH(m_view.verticalFov * Math::DegreesToRadians, static_cast<float>(OutputWidth) / static_cast<float>(OutputHeight), m_view.nearPlane, m_view.farPlane);
        }

        Level::LevelObject& AddMesh(const Core::Guid& model, const Math::Vector3& position, const Math::Vector3& scale)
        {
            Level::LevelObject* object = *m_level.CreateObject(Level::LevelObject::StaticType());
            object->GetTransform().SetLocalPosition(position);
            object->GetTransform().SetLocalScale(scale);
            auto* renderer = *object->AddComponent<MeshRenderer>();
            renderer->SetModel(Assets::AssetReference<Geometry::ModelAsset>(model));
            return *object;
        }

        Light& AddLight(LightType type, const Math::Vector3& position)
        {
            Level::LevelObject* object = *m_level.CreateObject(Level::LevelObject::StaticType());
            object->GetTransform().SetLocalPosition(position);
            object->GetTransform().SetLocalEulerAngles({ 90.0f, 0.0f, 0.0f });
            Light& light = **object->AddComponent<Light>();
            light.SetLightType(type);
            light.SetIntensity(8.0f);
            light.SetRange(6.0f);
            return light;
        }

        const RenderStatistics& Render()
        {
            RHI::Device& device = m_context->GetDevice();
            RHI::CommandList& commands = device.BeginFrame();
            m_context->GetRenderer().Render(commands, &m_level, m_view, m_output.get());
            device.EndFrame({});
            return m_context->GetRenderer().GetStatistics();
        }

        int BrightnessAt(const std::vector<uint8_t>& pixels, const Math::Vector3& world) const
        {
            Math::Vector3 ndc = (m_view.view * m_view.projection).TransformPoint(world);
            uint32_t x = static_cast<uint32_t>((ndc.x * 0.5f + 0.5f) * static_cast<float>(OutputWidth));
            uint32_t y = static_cast<uint32_t>((0.5f - ndc.y * 0.5f) * static_cast<float>(OutputHeight));
            size_t index = (static_cast<size_t>(y) * OutputWidth + x) * 4;
            return pixels[index] + pixels[index + 1] + pixels[index + 2];
        }

        std::vector<uint8_t> RenderPixels()
        {
            Render();
            std::vector<uint8_t> pixels;
            EXPECT_TRUE(ReadbackRGBA(m_context->GetDevice(), *m_output, pixels));
            return pixels;
        }

        std::vector<uint8_t> RenderPixels(bool localShadows, const std::string& name)
        {
            m_view.post.antiAliasing = AntiAliasing::None;
            m_view.shadows.localEnabled = localShadows;
            std::vector<uint8_t> pixels = RenderPixels();
            SavePng(m_context->GetDevice(), *m_output, Tests::TestOutputPath(name));
            return pixels;
        }

        void ExpectShadowOnlyBehindTheCube(const Math::Vector3& shadowed, const Math::Vector3& open, const std::string& name)
        {
            std::vector<uint8_t> without = RenderPixels(false, name + "Off.png");
            std::vector<uint8_t> with = RenderPixels(true, name + ".png");
            EXPECT_LT(static_cast<float>(BrightnessAt(with, shadowed)), static_cast<float>(BrightnessAt(without, shadowed)) * ShadowedRatio);
            EXPECT_NEAR(BrightnessAt(with, open), BrightnessAt(without, open), OpenTolerance);
        }

        std::unique_ptr<Runtime::RenderContext> m_context;
        std::unique_ptr<RHI::Texture> m_output;
        Level::Level m_level;
        Level::LevelObject* m_cube = nullptr;
        RenderView m_view;
    };
}

TEST_F(LocalShadowPassTests, ASpotAndAPointLightRenderSevenViews)
{
    AddLight(LightType::Spot, { 0.0f, 3.0f, 0.0f });
    AddLight(LightType::Point, { 2.0f, 1.5f, -1.0f });
    const RenderStatistics& statistics = Render();
    EXPECT_EQ(statistics.localShadowLights, 2u);
    EXPECT_EQ(statistics.localShadowViews, 7u);
    EXPECT_GT(statistics.shadowCasters, 0u);
}

TEST_F(LocalShadowPassTests, NoViewsWhenLocalShadowsAreOff)
{
    AddLight(LightType::Spot, { 0.0f, 3.0f, 0.0f });
    AddLight(LightType::Point, { 2.0f, 1.5f, -1.0f });
    m_view.shadows.localEnabled = false;
    const RenderStatistics& statistics = Render();
    EXPECT_EQ(statistics.localShadowLights, 0u);
    EXPECT_EQ(statistics.localShadowViews, 0u);
}

TEST_F(LocalShadowPassTests, NoViewsForLightsThatDoNotCastShadows)
{
    AddLight(LightType::Spot, { 0.0f, 3.0f, 0.0f }).SetCastShadows(false);
    AddLight(LightType::Point, { 2.0f, 1.5f, -1.0f }).SetCastShadows(false);
    const RenderStatistics& statistics = Render();
    EXPECT_EQ(statistics.localShadowLights, 0u);
    EXPECT_EQ(statistics.localShadowViews, 0u);
}

TEST_F(LocalShadowPassTests, PointLightsStopAtTheViewCap)
{
    uint32_t fitting = MaxLocalShadowViews / 6;
    for (uint32_t i = 0; i <= fitting; ++i)
    {
        AddLight(LightType::Point, { -2.5f + 0.5f * static_cast<float>(i), 1.5f, 0.0f });
    }
    const RenderStatistics& statistics = Render();
    EXPECT_EQ(statistics.localShadowLights, fitting);
    EXPECT_EQ(statistics.localShadowViews, fitting * 6);
}

TEST_F(LocalShadowPassTests, APointLightDarkensTheFloorBehindTheCube)
{
    Light& light = AddLight(LightType::Point, { -2.5f, 1.0f, 0.0f });
    light.SetIntensity(80.0f);
    light.SetRange(8.0f);
    ExpectShadowOnlyBehindTheCube({ 1.0f, 0.0f, 0.0f }, { -1.5f, 0.0f, -1.5f }, "DeimosForge_LocalShadowPoint");
}

TEST_F(LocalShadowPassTests, ASpotLightDarkensTheFloorBehindTheCube)
{
    Light& light = AddLight(LightType::Spot, { -2.0f, 3.0f, 0.0f });
    light.SetIntensity(40.0f);
    light.SetRange(8.0f);
    light.SetSpotAngles(50.0f, 60.0f);
    ExpectShadowOnlyBehindTheCube({ 1.2f, 0.0f, 0.0f }, { -2.0f, 0.0f, -1.0f }, "DeimosForge_LocalShadowSpot");
}

TEST_F(LocalShadowPassTests, ShadowsAreDrawnAgainOnlyWhenTheyChange)
{
    m_view.post.antiAliasing = AntiAliasing::None;
    Light& sun = AddLight(LightType::Directional, {});
    Light& lamp = AddLight(LightType::Point, { 2.0f, 1.5f, -1.0f });
    EXPECT_EQ(Render().shadowViewsDrawn, CascadeCount + PointLightViews);
    std::vector<uint8_t> drawn = RenderPixels();
    const RenderStatistics& statistics = m_context->GetRenderer().GetStatistics();
    EXPECT_EQ(statistics.shadowViewsDrawn, 0u);
    EXPECT_EQ(statistics.localShadowViews, PointLightViews);
    EXPECT_GT(statistics.shadowCasters, 0u);
    EXPECT_EQ(RenderPixels(), drawn);

    m_cube->GetTransform().SetLocalPosition({ 0.4f, 0.5f, 0.0f });
    EXPECT_GT(Render().shadowViewsDrawn, PointLightViews);
    EXPECT_EQ(Render().shadowViewsDrawn, 0u);

    lamp.GetTransform().SetLocalPosition({ 2.0f, 2.0f, -1.0f });
    EXPECT_EQ(Render().shadowViewsDrawn, PointLightViews);

    sun.GetTransform().SetLocalEulerAngles({ 50.0f, 0.0f, 0.0f });
    EXPECT_EQ(Render().shadowViewsDrawn, CascadeCount);

    m_context->GetResources().Clear();
    EXPECT_EQ(Render().shadowViewsDrawn, CascadeCount + PointLightViews);

    m_view.shadows.resolution /= 2;
    EXPECT_EQ(Render().shadowViewsDrawn, CascadeCount);
    EXPECT_EQ(Render().shadowViewsDrawn, 0u);
}

TEST_F(LocalShadowPassTests, ReusedShadowsLookLikeFreshOnes)
{
    m_view.post.antiAliasing = AntiAliasing::None;
    AddLight(LightType::Directional, {}).GetTransform().SetLocalEulerAngles({ 50.0f, -30.0f, 0.0f });
    AddLight(LightType::Spot, { -2.0f, 3.0f, 0.0f });
    std::vector<uint8_t> original = RenderPixels();
    m_cube->GetTransform().SetLocalPosition({ 0.0f, 2.0f, 0.0f });
    std::vector<uint8_t> raised = RenderPixels();
    EXPECT_NE(raised, original);
    m_context->GetResources().Clear();
    EXPECT_EQ(RenderPixels(), raised);
    m_cube->GetTransform().SetLocalPosition({ 0.0f, 0.5f, 0.0f });
    EXPECT_EQ(RenderPixels(), original);
}

TEST_F(LocalShadowPassTests, TwoViewsKeepTheirOwnShadows)
{
    m_view.post.antiAliasing = AntiAliasing::None;
    AddLight(LightType::Directional, {}).GetTransform().SetLocalEulerAngles({ 50.0f, -30.0f, 0.0f });
    std::vector<uint8_t> first = RenderPixels();
    RenderView home = m_view;
    m_view.id = 2;
    m_view.position = { 20.0f, 3.0f, -7.0f };
    m_view.view = Math::Matrix4::LookAtLH(m_view.position, { 0.0f, 0.5f, 0.0f }, Math::Vector3::Up());
    Render();
    m_view = home;
    EXPECT_EQ(RenderPixels(), first);
}

TEST_F(LocalShadowPassTests, ViewsWithDifferentAtlasSizesKeepTheirOwnShadows)
{
    m_view.post.antiAliasing = AntiAliasing::None;
    AddLight(LightType::Point, { -2.0f, 1.5f, -1.0f });
    RenderView editor = m_view;
    RenderView game = m_view;
    game.id = 2;
    game.shadows.localAtlasSize = LocalShadowAtlasSize::Size4096;
    m_view = game;
    std::vector<uint8_t> gameAlone = RenderPixels();
    m_view = editor;
    std::vector<uint8_t> editorAlone = RenderPixels();
    for (int frame = 0; frame < 2; ++frame)
    {
        m_view = game;
        EXPECT_EQ(RenderPixels(), gameAlone);
        EXPECT_EQ(m_context->GetRenderer().GetStatistics().shadowViewsDrawn, 0u);
        m_view = editor;
        EXPECT_EQ(RenderPixels(), editorAlone);
        EXPECT_EQ(m_context->GetRenderer().GetStatistics().shadowViewsDrawn, 0u);
    }
}

TEST_F(LocalShadowPassTests, AnAtlasSizeThatIsNoLongerUsedIsReleased)
{
    AddLight(LightType::Point, { -2.0f, 1.5f, -1.0f });
    Render();
    m_view.shadows.localAtlasSize = LocalShadowAtlasSize::Size4096;
    for (uint32_t render = 0; render < LocalShadowPass::UnusedAtlasRenders; ++render)
    {
        Render();
    }
    EXPECT_EQ(Render().shadowViewsDrawn, 0u);
    m_view.shadows.localAtlasSize = LocalShadowAtlasSize::Size8192;
    EXPECT_EQ(Render().shadowViewsDrawn, PointLightViews);
}

TEST_F(LocalShadowPassTests, OnlyMaskedMaterialsAffectTheirShadow)
{
    DrawItem item;
    item.material.baseColor[3] = 0.5f;
    auto describe = [&] { return DescribeShadowView(Math::Matrix4::Identity(), {}, { &item }, m_context->GetResources(), m_context->GetShaders()); };
    ShadowViewContents opaque = describe();
    item.material.baseColor[3] = 1.0f;
    EXPECT_EQ(describe(), opaque);
    item.material.materialFlags[2] = 1.0f;
    ShadowViewContents masked = describe();
    EXPECT_NE(masked, opaque);
    item.material.surface[3] = 0.9f;
    EXPECT_NE(describe(), masked);
}
