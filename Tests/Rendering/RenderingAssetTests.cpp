#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Geometry/ModelAsset.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/GpuResourceCache.h"
#include "Rendering/MaterialAsset.h"
#include "Rendering/TextureAsset.h"
#include "Rendering/TextureImportSettings.h"
#include "Serialization/BinaryStream.h"
#include "Serialization/ObjectSerializer.h"

#include <gtest/gtest.h>

#include <stb_image_write.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace DeimosForge;
using namespace DeimosForge::Geometry;
using namespace DeimosForge::Rendering;

namespace
{
    class RenderingProject
    {
    public:
        RenderingProject()
        {
            m_root = Tests::MakeTempDirectory("Rendering");
            std::filesystem::create_directories(m_root / "Assets");
        }

        ~RenderingProject()
        {
            Assets::AssetDatabase::Get().Close();
            std::error_code error;
            std::filesystem::remove_all(m_root, error);
        }

        std::filesystem::path Assets() const { return m_root / "Assets"; }
        void Open() { Assets::AssetDatabase::Get().Open(m_root); }

    private:
        std::filesystem::path m_root;
    };

    void ExpectOutwardWinding(const MeshData& mesh)
    {
        int consistent = 0;
        int total = 0;
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
        {
            const MeshVertex& a = mesh.vertices[mesh.indices[i]];
            const MeshVertex& b = mesh.vertices[mesh.indices[i + 1]];
            const MeshVertex& c = mesh.vertices[mesh.indices[i + 2]];
            Math::Vector3 face = Math::Vector3::Cross(b.position - a.position, c.position - a.position);
            if (face.LengthSquared() < 1.0e-12f)
            {
                continue;
            }
            Math::Vector3 normal = a.normal + b.normal + c.normal;
            consistent += Math::Vector3::Dot(face, normal) > 0.0f ? 1 : 0;
            ++total;
        }
        ASSERT_GT(total, 0);
        EXPECT_EQ(consistent, total) << mesh.name;
    }
}

TEST(RenderingAssetTests, BuiltinMeshesAreClosedAndWoundConsistently)
{
    for (const MeshData& mesh : { BuiltinAssets::CreateCube(), BuiltinAssets::CreateSphere(), BuiltinAssets::CreatePlane(), BuiltinAssets::CreateQuad(), BuiltinAssets::CreateCylinder(), BuiltinAssets::CreateCapsule() })
    {
        ExpectOutwardWinding(mesh);
        EXPECT_TRUE(mesh.bounds.IsValid());
    }
    MeshData cube = BuiltinAssets::CreateCube();
    EXPECT_EQ(cube.vertices.size(), 24u);
    EXPECT_EQ(cube.indices.size(), 36u);
    EXPECT_NEAR(cube.bounds.Size().x, 1.0f, 1.0e-5f);
    EXPECT_NEAR(BuiltinAssets::CreatePlane().bounds.Size().x, 10.0f, 1.0e-4f);
}

TEST(RenderingAssetTests, BuiltinAssetsLoadThroughDatabase)
{
    auto cube = Assets::AssetDatabase::Get().Load<ModelAsset>(BuiltinAssets::Cube());
    ASSERT_TRUE(Tests::Succeeded(cube));
    EXPECT_EQ(cube->GetMeshes().size(), 1u);
    EXPECT_EQ(cube->GetName(), "Cube");
    EXPECT_TRUE(Tests::Succeeded(Assets::AssetDatabase::Get().Load<MaterialAsset>(BuiltinAssets::DefaultMaterial())));
}

TEST(RenderingAssetTests, ImportsFbxIntoLeftHandedSpace)
{
    RenderingProject project;
    std::filesystem::path source = std::filesystem::path(DEIMOS_UFBX_DATA_DIR) / "blender_272_cube_7400_binary.fbx";
    ASSERT_TRUE(std::filesystem::exists(source));
    std::filesystem::copy_file(source, project.Assets() / "Cube.fbx");
    project.Open();
    const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecordByPath("Cube.fbx");
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->type, Assets::AssetType::Model);
    auto model = Assets::AssetDatabase::Get().Load<ModelAsset>(record->guid);
    ASSERT_TRUE(Tests::Succeeded(model));
    ASSERT_FALSE(model->GetMeshes().empty());
    const MeshData& mesh = model->GetMeshes()[0];
    EXPECT_EQ(mesh.indices.size() % 3, 0u);
    EXPECT_GE(mesh.vertices.size(), 8u);
    ExpectOutwardWinding(mesh);
    EXPECT_FALSE(model->GetNodes().empty());
}

TEST(RenderingAssetTests, ImportsPngWithMipChain)
{
    RenderingProject project;
    std::vector<uint8_t> pixels(8 * 4 * 4, 255);
    for (int i = 0; i < 8 * 4; ++i)
    {
        pixels[static_cast<size_t>(i) * 4 + 0] = i % 2 ? 255 : 0;
    }
    std::string path = (project.Assets() / "Checker.png").string();
    ASSERT_NE(stbi_write_png(path.c_str(), 8, 4, 4, pixels.data(), 8 * 4), 0);
    project.Open();
    const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecordByPath("Checker.png");
    ASSERT_NE(record, nullptr);
    auto texture = Assets::AssetDatabase::Get().Load<TextureAsset>(record->guid);
    ASSERT_TRUE(Tests::Succeeded(texture));
    EXPECT_EQ(texture->GetWidth(), 8u);
    EXPECT_EQ(texture->GetHeight(), 4u);
    EXPECT_EQ(texture->GetMips().size(), 4u);
    EXPECT_EQ(texture->GetPixelFormat(), TexturePixelFormat::RGBA8Srgb);
    const TextureMip& last = texture->GetMips().back();
    EXPECT_EQ(last.width, 1u);
    EXPECT_GT(last.pixels[0], 160);
    EXPECT_LT(last.pixels[0], 200);
}

TEST(RenderingAssetTests, ChangingTextureFilterSettingReimports)
{
    RenderingProject project;
    std::vector<uint8_t> pixels(4 * 4 * 4, 255);
    std::string path = (project.Assets() / "White.png").string();
    ASSERT_NE(stbi_write_png(path.c_str(), 4, 4, 4, pixels.data(), 4 * 4), 0);
    project.Open();
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    const Assets::AssetRecord* record = database.FindRecordByPath("White.png");
    ASSERT_NE(record, nullptr);
    Core::Guid guid = record->guid;
    auto texture = database.Load<TextureAsset>(guid);
    ASSERT_TRUE(Tests::Succeeded(texture));
    EXPECT_EQ(texture->GetFilter(), TextureFilterMode::Trilinear);

    std::unique_ptr<Reflection::EngineObject> settings = database.LoadImportSettings(*record);
    auto* textureSettings = Reflection::Cast<TextureImportSettings>(settings.get());
    ASSERT_NE(textureSettings, nullptr);
    EXPECT_EQ(textureSettings->filter, TextureFilterMode::Trilinear);
    textureSettings->filter = TextureFilterMode::Point;
    ASSERT_TRUE(database.SaveImportSettings(guid, *settings));

    auto reimported = database.Load<TextureAsset>(guid);
    ASSERT_TRUE(Tests::Succeeded(reimported));
    EXPECT_EQ(reimported->GetFilter(), TextureFilterMode::Point);
    auto reloaded = database.LoadImportSettings(*database.FindRecord(guid));
    EXPECT_EQ(Reflection::Cast<TextureImportSettings>(reloaded.get())->filter, TextureFilterMode::Point);
}

TEST(RenderingAssetTests, ImportSettingsChangedOnDiskReimport)
{
    RenderingProject project;
    std::vector<uint8_t> pixels(4 * 4 * 4, 255);
    std::filesystem::path path = project.Assets() / "White.png";
    ASSERT_NE(stbi_write_png(path.string().c_str(), 4, 4, 4, pixels.data(), 4 * 4), 0);
    project.Open();
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    Core::Guid guid = database.FindRecordByPath("White.png")->guid;
    auto texture = database.Load<TextureAsset>(guid);
    ASSERT_TRUE(Tests::Succeeded(texture));
    ASSERT_EQ(texture->GetFilter(), TextureFilterMode::Trilinear);

    std::filesystem::path metaPath = path;
    metaPath += Assets::AssetDatabase::MetaExtension;
    std::string meta = Core::FileSystem::ReadText(metaPath).value_or("");
    size_t filter = meta.find("Trilinear");
    ASSERT_NE(filter, std::string::npos);
    ASSERT_TRUE(Core::FileSystem::WriteText(metaPath, meta.replace(filter, std::string("Trilinear").size(), "Point")));
    int changes = 0;
    auto handle = database.OnAssetChanged.Subscribe([&](const Core::Guid& changed) { changes += changed == guid ? 1 : 0; });
    database.Refresh();
    database.Refresh();
    database.OnAssetChanged.Unsubscribe(handle);
    EXPECT_EQ(changes, 1);
    auto reimported = database.Load<TextureAsset>(guid);
    ASSERT_TRUE(Tests::Succeeded(reimported));
    EXPECT_EQ(reimported->GetFilter(), TextureFilterMode::Point);

    std::unique_ptr<Reflection::EngineObject> settings = database.LoadImportSettings(*database.FindRecord(guid));
    ASSERT_TRUE(database.SaveImportSettings(guid, *settings));
    uint64_t version = database.FindRecord(guid)->contentVersion;
    database.Refresh();
    EXPECT_EQ(database.FindRecord(guid)->contentVersion, version);
}

TEST(RenderingAssetTests, MaterialsRoundTripThroughJson)
{
    RenderingProject project;
    project.Open();
    MaterialAsset source;
    source.m_baseColor = { 0.25f, 0.5f, 0.75f, 1.0f };
    source.m_roughness = 0.1f;
    source.m_blendMode = BlendMode::Transparent;
    Serialization::JsonDocument document;
    Serialization::SerializeProperties(source, document, document.GetAllocator());
    Core::Guid guid = Assets::AssetDatabase::Get().CreateJsonAsset("Glass.material", document);
    auto material = Assets::AssetDatabase::Get().Load<MaterialAsset>(guid);
    ASSERT_TRUE(Tests::Succeeded(material));
    EXPECT_EQ(material->m_baseColor, source.m_baseColor);
    EXPECT_EQ(material->m_roughness, 0.1f);
    EXPECT_EQ(material->m_blendMode, BlendMode::Transparent);
}

namespace
{
    struct Bounds
    {
        Math::Vector3 lowest = Math::Vector3(1.0f, 1.0f, 1.0f) * std::numeric_limits<float>::max();
        Math::Vector3 highest = Math::Vector3(1.0f, 1.0f, 1.0f) * std::numeric_limits<float>::lowest();

        Math::Vector3 Size() const { return highest - lowest; }

        void Add(const Math::Vector3& point)
        {
            lowest = { std::min(lowest.x, point.x), std::min(lowest.y, point.y), std::min(lowest.z, point.z) };
            highest = { std::max(highest.x, point.x), std::max(highest.y, point.y), std::max(highest.z, point.z) };
        }
    };

    std::shared_ptr<ModelAsset> ImportModel(RenderingProject& project, const std::string& fileName)
    {
        std::filesystem::copy_file(std::filesystem::path(DEIMOS_UFBX_DATA_DIR) / fileName, project.Assets() / fileName);
        project.Open();
        auto model = Assets::AssetDatabase::Get().Load<ModelAsset>(Assets::AssetDatabase::Get().FindRecordByPath(fileName)->guid);
        EXPECT_TRUE(Tests::Succeeded(model));
        return model ? *model : nullptr;
    }
}

TEST(RenderingAssetTests, GeometryTransformsMoveTheImportedVertices)
{
    RenderingProject project;
    std::shared_ptr<ModelAsset> model = ImportModel(project, "max_geometry_transform_7700_binary.fbx");
    ASSERT_NE(model, nullptr);
    std::ifstream reference(std::filesystem::path(DEIMOS_UFBX_DATA_DIR) / "max_geometry_transform.obj");
    ASSERT_TRUE(reference.is_open());
    Bounds expected;
    for (std::string line; std::getline(reference, line);)
    {
        Math::Vector3 point;
        if (std::sscanf(line.c_str(), "v %f %f %f", &point.x, &point.y, &point.z) == 3)
        {
            expected.Add(point);
        }
    }
    Bounds imported;
    std::vector<Math::Matrix4> worlds;
    for (const ModelNode& node : model->GetNodes())
    {
        Math::Matrix4 local = Math::Matrix4::TRS(node.position, { node.rotation.x, node.rotation.y, node.rotation.z, node.rotation.w }, node.scale);
        worlds.push_back(node.parent >= 0 ? local * worlds[static_cast<size_t>(node.parent)] : local);
        if (const MeshData* mesh = model->GetMesh(node.mesh))
        {
            for (const MeshVertex& vertex : mesh->vertices)
            {
                imported.Add(worlds.back().TransformPoint(vertex.position));
            }
        }
    }
    float unit = imported.Size().x / expected.Size().x;
    ASSERT_GT(unit, 0.0f);
    EXPECT_NEAR(imported.Size().y, expected.Size().z * unit, 0.001f);
    EXPECT_NEAR(imported.Size().z, expected.Size().y * unit, 0.001f);
    EXPECT_NEAR(imported.lowest.y, expected.lowest.z * unit, 0.001f);
}

TEST(RenderingAssetTests, InstancesOfOneMeshKeepTheirOwnMaterials)
{
    RenderingProject project;
    std::shared_ptr<ModelAsset> model = ImportModel(project, "max_instanced_material_7700_binary.fbx");
    ASSERT_NE(model, nullptr);
    std::set<uint32_t> materials;
    size_t drawn = 0;
    for (const ModelNode& node : model->GetNodes())
    {
        if (const MeshData* mesh = model->GetMesh(node.mesh))
        {
            ++drawn;
            ASSERT_FALSE(mesh->subMeshes.empty());
            materials.insert(mesh->subMeshes[0].materialSlot);
        }
    }
    EXPECT_GT(drawn, 1u);
    EXPECT_EQ(materials.size(), drawn);
}

TEST(RenderingAssetTests, MissingTexturesAreLoadedWhenTheyAppear)
{
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    RenderingProject project;
    std::vector<uint8_t> pixels(4 * 4 * 4, 255);
    std::filesystem::path file = project.Assets() / "Box.png";
    ASSERT_NE(stbi_write_png(file.string().c_str(), 4, 4, 4, pixels.data(), 16), 0);
    project.Open();
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    Core::Guid texture = database.FindRecordByPath("Box.png")->guid;
    std::filesystem::path meta = database.MetaPathFor(file);
    std::filesystem::path away = project.Assets().parent_path();
    std::filesystem::rename(file, away / "Box.png");
    std::filesystem::rename(meta, away / "Box.png.meta");
    database.Refresh();
    GpuResourceCache& resources = context->GetResources();
    resources.ProcessInvalidations();
    EXPECT_EQ(resources.GetTexture(texture), nullptr);

    std::filesystem::rename(away / "Box.png.meta", meta);
    std::filesystem::rename(away / "Box.png", file);
    database.Refresh();
    resources.ProcessInvalidations();
    EXPECT_NE(resources.GetTexture(texture), nullptr);
}

TEST(RenderingAssetTests, DamagedCookedDataIsRefused)
{
    ModelAsset model;
    model.GetMeshes().emplace_back().name = "Mesh";
    TextureAsset texture;
    auto expectRefused = [](auto& asset, const std::vector<uint8_t>& valid, size_t headerSize)
    {
        using AssetClass = std::remove_reference_t<decltype(asset)>;
        for (size_t size = 0; size < std::min<size_t>(valid.size(), 256); ++size)
        {
            AssetClass cut;
            EXPECT_FALSE(cut.Deserialize(valid.data(), size)) << size;
        }
        for (uint64_t count : { std::numeric_limits<uint64_t>::max(), uint64_t{ 1 } << 40 })
        {
            Serialization::BinaryWriter writer;
            writer.WriteBytes(valid.data(), headerSize);
            writer.WriteVarUInt(count);
            AssetClass damaged;
            EXPECT_FALSE(damaged.Deserialize(writer.GetBuffer().data(), writer.GetBuffer().size())) << count;
        }
    };
    expectRefused(model, model.Serialize(), sizeof(uint32_t));
    expectRefused(texture, texture.Serialize(), 5 * sizeof(uint32_t));
}

TEST(RenderingAssetTests, CookedTexturesWhoseSizesDoNotFitAreRefused)
{
    auto isAccepted = [](TexturePixelFormat format, std::vector<TextureMip> mips, TextureFilterMode filter = TextureFilterMode::Point, TextureWrapMode wrap = TextureWrapMode::Clamp)
    {
        TextureAsset texture;
        texture.SetData(format, std::move(mips), filter, wrap, false);
        std::vector<uint8_t> cooked = texture.Serialize();
        return TextureAsset().Deserialize(cooked.data(), cooked.size());
    };
    auto mip = [](uint32_t width, uint32_t height, size_t bytes) { return TextureMip{ width, height, std::vector<uint8_t>(bytes) }; };
    EXPECT_TRUE(isAccepted(TexturePixelFormat::RGBA8, { mip(5, 2, 40), mip(2, 1, 8), mip(1, 1, 4) }));
    EXPECT_TRUE(isAccepted(TexturePixelFormat::RGBA8, { mip(4, 4, 64) }));
    EXPECT_TRUE(isAccepted(TexturePixelFormat::RGBA32Float, { mip(2, 1, 32) }));

    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(8192, 8192, 64) }));
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(0, 4, 0) }));
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(4, 0, 0) }));
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(0x80000000u, 0x80000000u, 0) })) << "the size overflows 64 bits to zero";
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA32Float, { mip(4, 4, 64) }));
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(4, 4, 64), mip(4, 4, 64) }));
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(1, 1, 4), mip(1, 1, 4) }));
    EXPECT_FALSE(isAccepted(static_cast<TexturePixelFormat>(3), { mip(4, 4, 64) }));
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(4, 4, 64) }, static_cast<TextureFilterMode>(4)));
    EXPECT_FALSE(isAccepted(TexturePixelFormat::RGBA8, { mip(4, 4, 64) }, TextureFilterMode::Point, static_cast<TextureWrapMode>(3)));
}

TEST(RenderingAssetTests, CookedModelsWithIndicesOutOfRangeAreRefused)
{
    auto isAccepted = [](const std::function<void(ModelAsset&)>& change)
    {
        ModelAsset model;
        MeshData& mesh = model.GetMeshes().emplace_back();
        mesh.vertices.resize(3);
        mesh.indices = { 0, 1, 2 };
        mesh.subMeshes = { { 0, 3, 0 } };
        model.GetNodes().resize(2);
        model.GetNodes()[1].parent = 0;
        model.GetNodes()[1].mesh = 0;
        change(model);
        std::vector<uint8_t> cooked = model.Serialize();
        return ModelAsset().Deserialize(cooked.data(), cooked.size());
    };
    EXPECT_TRUE(isAccepted([](ModelAsset&) {}));
    EXPECT_FALSE(isAccepted([](ModelAsset& model) { model.GetMeshes()[0].indices[1] = 3; }));
    EXPECT_FALSE(isAccepted([](ModelAsset& model) { model.GetMeshes()[0].subMeshes[0].indexCount = 4; }));
    EXPECT_FALSE(isAccepted([](ModelAsset& model) { model.GetMeshes()[0].subMeshes[0] = { 0xFFFFFFFF, 1, 0 }; }));
    EXPECT_FALSE(isAccepted([](ModelAsset& model) { model.GetNodes()[1].parent = 1; }));
    EXPECT_FALSE(isAccepted([](ModelAsset& model) { model.GetNodes()[1].parent = -2; }));
    EXPECT_FALSE(isAccepted([](ModelAsset& model) { model.GetNodes()[1].mesh = 1; }));
}
