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

    std::vector<std::string> CleanEnvironment(const std::filesystem::path& home)
    {
        std::vector<std::string> environment = { "HOME=" + home.string() };
#if defined(_WIN32)
        std::string system = std::string(std::getenv("SystemRoot")) + "\\System32";
        environment.push_back("PATH=" + system);
        for (const char* name : { "SystemRoot", "SystemDrive", "ComSpec", "ProgramFiles", "ProgramFiles(x86)", "ProgramData", "TEMP", "TMP" })
        {
            if (const char* value = std::getenv(name))
            {
                environment.push_back(std::string(name) + "=" + value);
            }
        }
#else
        environment.push_back("PATH=/usr/bin:/bin");
#endif
        return environment;
    }
}
