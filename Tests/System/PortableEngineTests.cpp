#include "Common/TestUtilities.h"
#include "Core/EngineInfo.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Core/SharedLibrary.h"
#include "Core/StringUtils.h"
#include "EditorContext.h"
#include "GameBuilder.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/EngineStamp.h"
#include "Scripts/ScriptFiles.h"

#include <gtest/gtest.h>

#include <cstdlib>

using namespace BrightBox3D;

namespace
{
    constexpr const char* ProjectName = "PortableGame";

    class PortableEngineTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_root = Tests::MakeTempDirectory("Portable Engine");
            m_engine = m_root / "Installed Engine";
            m_project = m_root / "My Projects" / ProjectName;
            Core::ProcessResult installed = Core::Process::Run({ BRIGHT_CMAKE_COMMAND, "--install", BRIGHT_BUILD_DIR, "--prefix", m_engine.string(), "--component", BRIGHT_PACKAGE_COMPONENT, "--config", BRIGHT_BUILD_CONFIGURATION });
            ASSERT_EQ(installed.exitCode, 0) << installed.output;
        }

        void TearDown() override
        {
            std::error_code ignored;
            std::filesystem::remove_all(m_root, ignored);
        }

        void CreateProject() const
        {
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(m_project, ProjectName)));
            ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::CreateScript(m_project / "Scripts", "", "Spinner", Editor::ScriptTemplate::Component)));
        }

        void MoveEngine(const std::filesystem::path& name)
        {
            std::filesystem::path moved = m_root / name;
            std::filesystem::rename(m_engine, moved);
            m_engine = moved;
        }

        std::vector<std::string> CleanEnvironment() const
        {
            std::vector<std::string> environment = { "HOME=" + (m_root / "Home").string() };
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

        Core::ProcessResult BuildGame() const
        {
            return Core::Process::Run({ (m_engine / "BrightEditor").string(), m_project.string(), "--build" }, m_engine, nullptr, Core::ProcessConsole::Default, CleanEnvironment());
        }

        std::filesystem::path GetOutput() const
        {
            return m_project / "Build" / Runtime::BuildLayout::PlatformFolderName();
        }

        std::filesystem::path m_root;
        std::filesystem::path m_engine;
        std::filesystem::path m_project;
    };
}

TEST_F(PortableEngineTests, MovedEngineCompilesScriptsAndBuildsAGame)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject());
    MoveEngine(u8"Moved Engin\u0113");
    Core::ProcessResult built = BuildGame();
    ASSERT_EQ(built.exitCode, 0) << built.output;
    EXPECT_EQ(built.output.find("[Error]"), std::string::npos) << built.output;

    std::string module = Core::SharedLibrary::PlatformFileName(ProjectName);
    ASSERT_TRUE(std::filesystem::exists(GetOutput() / module)) << built.output;
    EXPECT_TRUE(Runtime::EngineStamp::IsCurrent(m_project / "Binaries"));
    EXPECT_EQ(Runtime::BuildLayout::FindSystemLibraries(GetOutput()).size(), Runtime::BuildLayout::FindSystemLibraries(m_engine).size());
    std::optional<std::string> licenses = Core::FileSystem::ReadText(GetOutput() / Runtime::BuildLayout::LicensesFileName);
    ASSERT_TRUE(licenses);
    EXPECT_NE(licenses->find("FreeType"), std::string::npos);
#if defined(_WIN32)
    EXPECT_TRUE(std::filesystem::exists(GetOutput() / "msvcp140.dll"));
#endif

    std::string repository = Core::ToLower(std::filesystem::path(BRIGHT_REPOSITORY_DIR).generic_string());
    for (const char* file : { "CMakeCache.txt", "build.ninja" })
    {
        std::optional<std::string> text = Core::FileSystem::ReadText(m_project / "Cache" / "Build" / file);
        ASSERT_TRUE(text) << file;
        EXPECT_EQ(Core::ToLower(Core::ReplaceAll(*text, "\\", "/")).find(repository), std::string::npos) << file;
    }

    Core::ProcessResult run = Core::Process::Run({ (GetOutput() / ProjectName).string(), "--frames", "5" }, GetOutput(), nullptr, Core::ProcessConsole::Default, CleanEnvironment());
    EXPECT_EQ(run.exitCode, 0) << run.output;
    EXPECT_EQ(run.output.find("[Error]"), std::string::npos) << run.output;

    std::filesystem::path script = m_project / "Scripts" / "Spinner.cpp";
    std::optional<std::string> source = Core::FileSystem::ReadText(script);
    ASSERT_TRUE(source);
    ASSERT_TRUE(Core::FileSystem::WriteText(script, *source + "\nbroken\n"));
    Core::ProcessResult broken = BuildGame();
    EXPECT_EQ(broken.exitCode, 1) << broken.output;
    ASSERT_TRUE(Core::FileSystem::WriteText(script, *source));

    MoveEngine("Moved Again");
    std::filesystem::remove_all(GetOutput());
    Core::ProcessResult rebuilt = BuildGame();
    EXPECT_EQ(rebuilt.exitCode, 0) << rebuilt.output;
    EXPECT_EQ(rebuilt.output.find("[Error]"), std::string::npos) << rebuilt.output;
    EXPECT_TRUE(std::filesystem::exists(GetOutput() / module)) << rebuilt.output;
}
