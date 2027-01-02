#include "RHI/ShaderCompiler.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <iostream>

using namespace DeimosForge;
using namespace DeimosForge::RHI;

TEST(ShaderDumpTests, DumpMetal)
{
    const char* file = std::getenv("DEIMOS_DUMP_SHADER");
    const char* entry = std::getenv("DEIMOS_DUMP_ENTRY");
    if (!file || !entry)
    {
        GTEST_SKIP();
    }
    std::filesystem::path shaders = DEIMOS_ENGINE_CONTENT_DIR "/Shaders";
    Core::Result<std::string> source = ShaderCompiler::Preprocess(shaders / file, shaders);
    ASSERT_TRUE(source) << source.GetError().GetText();
    ShaderDesc desc;
    desc.source = *source;
    desc.entryPoint = entry;
    desc.stage = std::getenv("DEIMOS_DUMP_VERTEX") ? ShaderStage::Vertex : ShaderStage::Pixel;
    Core::Result<MetalShaderSource> result = ShaderCompiler::CompileToMetal(desc);
    ASSERT_TRUE(result) << result.GetError().GetText();
    std::cout << result->source << std::endl;
}
