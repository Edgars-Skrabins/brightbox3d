#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"

#include <gtest/gtest.h>

using namespace DeimosForge;

namespace
{
    Core::ProcessResult CheckModules(const std::filesystem::path& root)
    {
        return Core::Process::Run({ DEIMOS_CMAKE_COMMAND, "-DDEIMOS_ROOT=" + root.generic_string(), "-P", DEIMOS_REPOSITORY_DIR "/cmake/CheckModuleDependencies.cmake" });
    }
}

TEST(ModuleDependencyTests, TheEngineMayNotIncludeAPackage)
{
    std::filesystem::path root = Tests::MakeTempDirectory("ModuleDependencies");
    std::filesystem::path repository = DEIMOS_REPOSITORY_DIR;
    for (const char* folder : { "Engine/Source", "Packages" })
    {
        std::filesystem::create_directories(root / folder);
        std::filesystem::copy(repository / folder, root / folder, std::filesystem::copy_options::recursive);
    }
    Core::ProcessResult allowed = CheckModules(root);
    ASSERT_EQ(allowed.exitCode, 0) << allowed.output;

    ASSERT_TRUE(Core::FileSystem::WriteText(root / "Engine/Source/Level/Forbidden.h", "#include \"Physics/Collider.h\"\n"));
    Core::ProcessResult forbidden = CheckModules(root);
    EXPECT_NE(forbidden.exitCode, 0);
    EXPECT_NE(forbidden.output.find("'Level' may not include 'Physics'"), std::string::npos) << forbidden.output;
}
