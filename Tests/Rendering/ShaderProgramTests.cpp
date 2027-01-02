#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Rendering/ShaderLibrary.h"
#include "Rendering/ShaderProgram.h"
#include "RHI/Device.h"
#include "RHI/ShaderCompiler.h"

#include <gtest/gtest.h>

#include <iterator>
#include <unordered_set>

using namespace DeimosForge;
using Rendering::ShaderProgram;

TEST(ShaderProgramTests, EveryProgramCompilesBothStages)
{
    std::unique_ptr<Runtime::RenderContext> context = Tests::CreateTestRenderContext();
    ASSERT_NE(context, nullptr);
    Rendering::ShaderLibrary& shaders = context->GetShaders();
    for (int index = 0; index < static_cast<int>(ShaderProgram::Count); ++index)
    {
        ShaderProgram program = static_cast<ShaderProgram>(index);
        const Rendering::ShaderProgramInfo& info = Rendering::GetShaderProgramInfo(program);
        EXPECT_NE(shaders.Get(program, RHI::ShaderStage::Vertex), nullptr) << info.name;
        EXPECT_NE(shaders.Get(program, RHI::ShaderStage::Pixel), nullptr) << info.name;
    }
}

TEST(ShaderProgramTests, IncludesAreFoundNextToTheFileFirst)
{
    std::filesystem::path root = Tests::MakeTempDirectory("ShaderIncludes");
    std::filesystem::path engine = root / "Engine";
    std::filesystem::path package = root / "Package";
    ASSERT_TRUE(Core::FileSystem::WriteText(engine / "Shared.hlsl", "engine shared\n#include \"Nested.hlsl\"\n"));
    ASSERT_TRUE(Core::FileSystem::WriteText(engine / "Nested.hlsl", "engine nested\n"));
    ASSERT_TRUE(Core::FileSystem::WriteText(engine / "Local.hlsl", "engine local\n"));
    ASSERT_TRUE(Core::FileSystem::WriteText(package / "Local.hlsl", "package local\n"));
    ASSERT_TRUE(Core::FileSystem::WriteText(package / "Main.hlsl", "#include \"Shared.hlsl\"\n#include \"Local.hlsl\"\n"));
    Core::Result<std::string> source = RHI::ShaderCompiler::Preprocess(package / "Main.hlsl", engine);
    ASSERT_TRUE(Tests::Succeeded(source));
    EXPECT_NE(source->find("engine shared"), std::string::npos);
    EXPECT_NE(source->find("engine nested"), std::string::npos);
    EXPECT_NE(source->find("package local"), std::string::npos);
    EXPECT_EQ(source->find("engine local"), std::string::npos);
}

TEST(ShaderProgramTests, PipelineKeysDifferByEveryField)
{
    using Change = void (*)(RHI::PipelineDesc&);
    const Change changes[] = {
        [](RHI::PipelineDesc& desc) { desc.topology = RHI::PrimitiveTopology::LineList; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.cullMode = RHI::CullMode::None; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.wireframe = true; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.frontCounterClockwise = true; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.depthBias = 1; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.slopeScaledDepthBias = 1.5f; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.depthBiasClamp = 0.5f; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.depthClip = false; },
        [](RHI::PipelineDesc& desc) { desc.rasterizer.scissor = true; },
        [](RHI::PipelineDesc& desc) { desc.depthStencil.depthTest = false; },
        [](RHI::PipelineDesc& desc) { desc.depthStencil.depthWrite = false; },
        [](RHI::PipelineDesc& desc) { desc.depthStencil.depthCompare = RHI::CompareFunction::Always; },
        [](RHI::PipelineDesc& desc) { desc.blend[0] = RHI::BlendState::AlphaBlend(); },
        [](RHI::PipelineDesc& desc) { desc.blend[0] = RHI::BlendState::Additive(); },
        [](RHI::PipelineDesc& desc) { desc.blend[1].writeMask = 0; },
        [](RHI::PipelineDesc& desc) { desc.colorFormats = { RHI::Format::BGRA8Unorm }; },
        [](RHI::PipelineDesc& desc) { desc.colorFormats.push_back(RHI::Format::RGBA8Unorm); },
        [](RHI::PipelineDesc& desc) { desc.depthFormat = RHI::Format::Depth32Float; }
    };
    RHI::PipelineDesc base;
    base.colorFormats = { RHI::Format::RGBA8Unorm };
    Rendering::PipelineKeyHash hash;
    Rendering::PipelineKey baseKey(ShaderProgram::Lines, base);
    Rendering::PipelineKey otherProgram(ShaderProgram::Tonemap, base);
    EXPECT_EQ(baseKey, Rendering::PipelineKey(ShaderProgram::Lines, base));
    EXPECT_FALSE(otherProgram == baseKey);
    std::unordered_set<size_t> hashes = { hash(baseKey), hash(otherProgram) };
    for (Change change : changes)
    {
        RHI::PipelineDesc desc = base;
        change(desc);
        Rendering::PipelineKey key(ShaderProgram::Lines, desc);
        EXPECT_FALSE(key == baseKey);
        hashes.insert(hash(key));
    }
    EXPECT_EQ(hashes.size(), std::size(changes) + 2);
}
