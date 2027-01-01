#include "Common/TestUtilities.h"

#include "Common/TempDirectories.h"

#include <cstdlib>

namespace DeimosForge::Tests
{
    namespace
    {
        constexpr const char* OutputVariable = "DEIMOS_TEST_OUTPUT";
    }

    std::filesystem::path MakeTempDirectory(const std::string& name)
    {
        return TempDirectories::Get().Create(name);
    }

    std::filesystem::path TestOutputPath(const std::string& fileName)
    {
        const char* directory = std::getenv(OutputVariable);
        return (directory ? std::filesystem::path(directory) : std::filesystem::temp_directory_path()) / fileName;
    }

    std::unique_ptr<Runtime::RenderContext> CreateTestRenderContext()
    {
        return Runtime::RenderContext::Create(nullptr, DEIMOS_ENGINE_CONTENT_DIR "/Shaders");
    }
}
