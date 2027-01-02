#include "Common/TestUtilities.h"
#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Core/SharedLibrary.h"
#include "Core/StringUtils.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "GameBuilder.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/EngineStamp.h"
#include "Scripts/ScriptFiles.h"

#include <gtest/gtest.h>

using namespace DeimosForge;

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
            ASSERT_NO_FATAL_FAILURE(InstallEngine());
        }

        void InstallEngine() const
        {
            Core::ProcessResult installed = Core::Process::Run({ DEIMOS_CMAKE_COMMAND, "--install", DEIMOS_BUILD_DIR, "--prefix", m_engine.string(), "--component", DEIMOS_PACKAGE_COMPONENT, "--config", DEIMOS_BUILD_CONFIGURATION });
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
            ASSERT_TRUE(Tests::Succeeded(Runtime::ProjectPackages({ { .name = "Physics" } }).Save(m_project)));
            std::filesystem::path script = m_project / "Scripts" / "Spinner.cpp";
            std::optional<std::string> source = Core::FileSystem::ReadText(script);
            ASSERT_TRUE(source);
            ASSERT_TRUE(Core::FileSystem::WriteText(script, *source + "\n#include \"Physics/Rigidbody.h\"\nconst DeimosForge::Reflection::TypeInfo& SpinnerBody = DeimosForge::Physics::Rigidbody::StaticType();\n"));
        }

        void MoveEngine(const std::filesystem::path& name)
        {
            std::filesystem::path moved = m_root / name;
            std::filesystem::rename(m_engine, moved);
            m_engine = moved;
        }

        std::vector<std::string> CleanEnvironment() const
        {
            return Tests::CleanEnvironment(m_root / "Home");
        }

        Core::ProcessResult BuildGame() const
        {
            return Core::Process::Run({ (m_engine / "DeimosEditor").string(), m_project.string(), "--build" }, m_engine, nullptr, Core::ProcessConsole::Default, CleanEnvironment());
        }

        Core::ProcessResult PlayProject() const
        {
            return Core::Process::Run({ (m_engine / "DeimosPlayer").string(), "--project", m_project.string(), "--frames", "5" }, m_engine, nullptr, Core::ProcessConsole::Default, CleanEnvironment());
        }

        static void WriteFingerprint(const std::filesystem::path& directory)
        {
            ASSERT_TRUE(Core::FileSystem::WriteText(directory / Runtime::EngineStamp::FileName, "another build"));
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
    EXPECT_TRUE(std::filesystem::exists(GetOutput() / Core::SharedLibrary::PlatformFileName("DeimosPhysics")));
    EXPECT_FALSE(std::filesystem::exists(GetOutput() / Core::SharedLibrary::PlatformFileName("DeimosUI")));
    EXPECT_TRUE(Runtime::EngineStamp::IsCurrent(m_project / "Binaries"));
    EXPECT_EQ(Runtime::BuildLayout::FindSystemLibraries(GetOutput()).size(), Runtime::BuildLayout::FindSystemLibraries(m_engine).size());
    std::optional<std::string> licenses = Core::FileSystem::ReadText(GetOutput() / Runtime::BuildLayout::LicensesFileName);
    ASSERT_TRUE(licenses);
    EXPECT_NE(licenses->find("FreeType"), std::string::npos);
#if defined(_WIN32)
    EXPECT_TRUE(std::filesystem::exists(GetOutput() / "msvcp140.dll"));
#endif

    std::string repository = Core::ToLower(std::filesystem::path(DEIMOS_REPOSITORY_DIR).generic_string());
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

TEST_F(PortableEngineTests, AnEngineThatChangedOnDiskIsNotUsed)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject());
    std::filesystem::path header = m_engine / "Engine" / "Source" / "Framework" / "PlayableLevelObject.h";
    std::optional<std::string> original = Core::FileSystem::ReadText(header);
    ASSERT_TRUE(original);
    ASSERT_TRUE(Core::FileSystem::WriteText(header, *original + "\n"));
    Core::ProcessResult refused = BuildGame();
    EXPECT_EQ(refused.exitCode, 1) << refused.output;
    EXPECT_NE(refused.output.find(Editor::Text(Editor::EditorText::EngineChangedError)), std::string::npos) << refused.output;
    EXPECT_NE(refused.output.find(Editor::Text(Editor::EditorText::BuildWithChangedEngine)), std::string::npos) << refused.output;
    EXPECT_FALSE(std::filesystem::exists(GetOutput()));

    ASSERT_TRUE(Core::FileSystem::WriteText(header, *original));
    Core::ProcessResult built = BuildGame();
    EXPECT_EQ(built.exitCode, 0) << built.output;

    std::filesystem::remove_all(GetOutput());
    ASSERT_NO_FATAL_FAILURE(WriteFingerprint(m_engine));
    Core::ProcessResult replaced = BuildGame();
    EXPECT_EQ(replaced.exitCode, 1) << replaced.output;
    EXPECT_NE(replaced.output.find(Editor::Text(Editor::EditorText::BuildWithChangedEngine)), std::string::npos) << replaced.output;
    EXPECT_FALSE(std::filesystem::exists(GetOutput()));
}

TEST_F(PortableEngineTests, GameCodeFromAnotherEngineBuildIsCompiledAgain)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject());
    Core::ProcessResult first = BuildGame();
    ASSERT_EQ(first.exitCode, 0) << first.output;

    std::filesystem::path binaries = m_project / "Binaries";
    std::filesystem::path compiled = m_project / "Cache" / "Build";
    std::vector<std::filesystem::path> objects;
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(compiled / "CMakeFiles" / (std::string(ProjectName) + ".dir")))
    {
        if (entry.path().filename().string().starts_with("Spinner."))
        {
            objects.push_back(entry.path());
        }
    }
    ASSERT_EQ(objects.size(), 2u);
    std::filesystem::file_time_type compiledAt = std::filesystem::file_time_type::clock::now();
    std::filesystem::file_time_type configuredAt = std::filesystem::last_write_time(compiled / "CMakeCache.txt");

    ASSERT_NO_FATAL_FAILURE(WriteFingerprint(binaries));
    ASSERT_NO_FATAL_FAILURE(WriteFingerprint(compiled));
    Core::ProcessResult played = PlayProject();
    EXPECT_EQ(played.exitCode, 1) << played.output;
    EXPECT_NE(played.output.find(Core::Text(Core::EngineText::PlayerModuleOutdated)), std::string::npos) << played.output;
    EXPECT_EQ(played.output.find(Core::Text(Core::EngineText::GameModuleLoaded, ProjectName, 1)), std::string::npos) << played.output;

    Core::ProcessResult rebuilt = BuildGame();
    ASSERT_EQ(rebuilt.exitCode, 0) << rebuilt.output;
    EXPECT_NE(rebuilt.output.find(Editor::Text(Editor::EditorText::GameModuleOutdated)), std::string::npos) << rebuilt.output;
    for (const std::filesystem::path& object : objects)
    {
        EXPECT_GT(std::filesystem::last_write_time(object), compiledAt) << object;
    }
    EXPECT_EQ(std::filesystem::last_write_time(compiled / "CMakeCache.txt"), configuredAt);
    EXPECT_TRUE(Runtime::EngineStamp::IsCurrent(binaries));
    EXPECT_TRUE(Runtime::EngineStamp::IsCurrent(compiled));
}

TEST_F(PortableEngineTests, AnEngineReinstalledOverAnOlderOneCompilesScripts)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject());
    ASSERT_TRUE(Core::FileSystem::WriteText(m_engine / "Engine" / "Source" / "Core" / "RemovedSince.h", "#pragma once\n"));
    ASSERT_NO_FATAL_FAILURE(InstallEngine());
    ASSERT_TRUE(std::filesystem::exists(m_engine / "Engine" / "Source" / "Core" / "RemovedSince.h"));
    Core::ProcessResult built = BuildGame();
    EXPECT_EQ(built.exitCode, 0) << built.output;
    EXPECT_TRUE(std::filesystem::exists(GetOutput())) << built.output;
}
