#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Geometry/ModelAsset.h"
#include "Level/Level.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/DrawCollector.h"
#include "Rendering/FrameLighting.h"
#include "Rendering/GpuResourceCache.h"
#include "Rendering/Light.h"
#include "Rendering/MaterialAsset.h"
#include "Rendering/MeshRenderer.h"
#include "Rendering/RenderConstants.h"
#include "Rendering/RenderTargets.h"
#include "Rendering/RenderView.h"
#include "Rendering/TextureImportSettings.h"
#include "Runtime/RenderContext.h"
#include "Serialization/ObjectSerializer.h"
#include "Shaders/ShaderBindings.h"

#include <gtest/gtest.h>
#include <stb_image_write.h>

#include <filesystem>
#include <memory>

using namespace BrightBox3D;
using namespace BrightBox3D::Rendering;

namespace
{
    Light& AddLight(Level::Level& level, LightType type, const Math::Vector3& position)
    {
        Level::LevelObject* object = *level.CreateObject(Level::LevelObject::StaticType());
        object->GetTransform().SetLocalPosition(position);
        Light& light = **object->AddComponent<Light>();
        light.SetLightType(type);
        return light;
    }

    const LightConstants& Constants(const FrameLighting& lighting)
    {
        return *reinterpret_cast<const LightConstants*>(lighting.lightConstants.data());
    }

    class DrawCollectorTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_context = Tests::CreateTestRenderContext();
            ASSERT_NE(m_context, nullptr);
            m_collector = std::make_unique<DrawCollector>(m_context->GetResources(), m_statistics);
        }

        std::unique_ptr<Runtime::RenderContext> m_context;
        RenderStatistics m_statistics;
        std::unique_ptr<DrawCollector> m_collector;
    };
}

TEST_F(DrawCollectorTests, ShadowCastingPointAndSpotLightsBecomeCandidates)
{
    Level::Level level;
    AddLight(level, LightType::Directional, { 0.0f, 5.0f, 0.0f });
    AddLight(level, LightType::Point, { 1.0f, 2.0f, 3.0f }).SetRange(6.0f);
    Light& spot = AddLight(level, LightType::Spot, { -1.0f, 3.0f, 0.0f });
    spot.SetSpotAngles(20.0f, 30.0f);
    spot.SetIntensity(4.0f);
    spot.SetShadowResolution(ShadowResolution::High);
    spot.SetShadowBias(0.002f);
    spot.SetShadowNormalBias(0.75f);
    AddLight(level, LightType::Point, { 0.0f, 1.0f, 0.0f }).SetCastShadows(false);

    FrameLighting lighting;
    m_collector->CollectLights(&level, RenderView(), lighting);

    ASSERT_EQ(lighting.localShadowCandidates.size(), 2u);
    const LocalShadowCandidate& point = lighting.localShadowCandidates[0];
    EXPECT_EQ(point.lightIndex, 1u);
    EXPECT_EQ(point.type, LightType::Point);
    EXPECT_EQ(point.position, Math::Vector3(1.0f, 2.0f, 3.0f));
    EXPECT_FLOAT_EQ(point.range, 6.0f);
    EXPECT_EQ(point.maxTileSize, 1024u);

    const LocalShadowCandidate& candidate = lighting.localShadowCandidates[1];
    EXPECT_EQ(candidate.lightIndex, 2u);
    EXPECT_EQ(candidate.type, LightType::Spot);
    EXPECT_FLOAT_EQ(candidate.outerAngle, 30.0f);
    EXPECT_FLOAT_EQ(candidate.intensity, 4.0f);
    EXPECT_EQ(candidate.maxTileSize, 2048u);
    EXPECT_FLOAT_EQ(candidate.bias, 0.002f);
    EXPECT_FLOAT_EQ(candidate.normalBias, 0.75f);
}

TEST_F(DrawCollectorTests, NoCandidatesWhenLocalShadowsAreOff)
{
    Level::Level level;
    AddLight(level, LightType::Point, { 0.0f, 1.0f, 0.0f });
    FrameLighting lighting;

    RenderView localOff;
    localOff.shadows.localEnabled = false;
    m_collector->CollectLights(&level, localOff, lighting);
    EXPECT_TRUE(lighting.localShadowCandidates.empty());

    RenderView allOff;
    allOff.shadows.enabled = false;
    m_collector->CollectLights(&level, allOff, lighting);
    EXPECT_TRUE(lighting.localShadowCandidates.empty());
}

TEST_F(DrawCollectorTests, CandidatesAreRebuiltEachFrame)
{
    Level::Level level;
    AddLight(level, LightType::Spot, { 0.0f, 1.0f, 0.0f });
    FrameLighting lighting;
    m_collector->CollectLights(&level, RenderView(), lighting);
    m_collector->CollectLights(&level, RenderView(), lighting);
    EXPECT_EQ(lighting.localShadowCandidates.size(), 1u);
}

TEST_F(DrawCollectorTests, EveryLightStartsWithoutALocalShadowIndex)
{
    Level::Level level;
    AddLight(level, LightType::Directional, { 0.0f, 5.0f, 0.0f });
    AddLight(level, LightType::Point, { 0.0f, 1.0f, 0.0f });
    AddLight(level, LightType::Spot, { 0.0f, 1.0f, 0.0f });
    FrameLighting lighting;
    m_collector->CollectLights(&level, RenderView(), lighting);
    ASSERT_EQ(lighting.lightCount, 3u);
    for (uint32_t i = 0; i < lighting.lightCount; ++i)
    {
        EXPECT_FLOAT_EQ(Constants(lighting).lights[i].spotShadow[3], -1.0f) << i;
    }
}

TEST_F(DrawCollectorTests, EveryMaterialMapKeepsItsOwnSampler)
{
    std::filesystem::path root = Tests::MakeTempDirectory("Samplers");
    std::filesystem::create_directories(root / "Assets");
    const uint8_t pixel[] = { 255, 255, 255, 255 };
    stbi_write_png((root / "Assets" / "Base.png").string().c_str(), 1, 1, 4, pixel, 4);
    stbi_write_png((root / "Assets" / "Emissive.png").string().c_str(), 1, 1, 4, pixel, 4);
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    ASSERT_TRUE(database.Open(root));
    MaterialAsset material;
    material.m_baseColorMap.guid = database.FindRecordByPath("Base.png")->guid;
    material.m_emissiveMap.guid = database.FindRecordByPath("Emissive.png")->guid;
    TextureImportSettings settings;
    settings.filter = TextureFilterMode::Point;
    settings.wrap = TextureWrapMode::Clamp;
    ASSERT_TRUE(database.SaveImportSettings(material.m_baseColorMap.guid, settings));
    settings.filter = TextureFilterMode::Trilinear;
    settings.wrap = TextureWrapMode::Mirror;
    ASSERT_TRUE(database.SaveImportSettings(material.m_emissiveMap.guid, settings));
    Serialization::JsonDocument document;
    Serialization::SerializeProperties(material, document, document.GetAllocator());
    Core::Guid materialAsset = database.CreateJsonAsset("Glow.material", document);

    Level::Level level;
    MeshRenderer& renderer = **(*level.CreateObject(Level::LevelObject::StaticType()))->AddComponent<MeshRenderer>();
    renderer.SetModel(Assets::AssetReference<Geometry::ModelAsset>(BuiltinAssets::Cube()));
    renderer.SetMaterial(0, Assets::AssetReference<MaterialAsset>(materialAsset));
    RenderTargets targets;
    m_collector->CollectDraws(&level, RenderView(), targets, Math::Frustum());

    ASSERT_EQ(m_collector->GetDrawItems().size(), 1u);
    const MaterialBinding& binding = m_collector->GetDrawItems()[0].material;
    GpuResourceCache& resources = m_context->GetResources();
    EXPECT_EQ(binding.samplers[BRIGHT_SLOT_BASE_COLOR_SAMPLER], resources.GetSampler(TextureFilterMode::Point, TextureWrapMode::Clamp));
    EXPECT_EQ(binding.samplers[BRIGHT_SLOT_EMISSIVE_SAMPLER], resources.GetSampler(TextureFilterMode::Trilinear, TextureWrapMode::Mirror));
    EXPECT_NE(binding.samplers[BRIGHT_SLOT_BASE_COLOR_SAMPLER], binding.samplers[BRIGHT_SLOT_EMISSIVE_SAMPLER]);
    database.Close();
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
}
