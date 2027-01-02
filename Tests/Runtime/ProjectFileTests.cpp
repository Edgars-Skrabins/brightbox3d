#include "Common/TestUtilities.h"
#include "Core/EngineInfo.h"
#include "Core/FileSystem.h"
#include "Core/Guid.h"
#include "Runtime/GameManifest.h"
#include "Runtime/Project.h"
#include "Serialization/Json.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace DeimosForge;

namespace
{
}

TEST(ProjectFileTests, SampleProjectWithNestedSettingsLoads)
{
    std::filesystem::path directory = Tests::MakeTempDirectory("Project");
    std::filesystem::copy_file(std::filesystem::path(DEIMOS_SAMPLES_DIR) / "ArenaDemo" / Runtime::Project::FileName, directory / Runtime::Project::FileName);
    Runtime::Project project;
    ASSERT_TRUE(Tests::Succeeded(project.Open(directory)));
    EXPECT_EQ(project.GetName(), "ArenaDemo");
    EXPECT_EQ(project.GetGameModuleName(), "ArenaDemo");
    EXPECT_EQ(project.GetStartupLevel(), Core::Guid::Parse("8660f0967eb8f80adf88b2b3281c4293"));
    EXPECT_NEAR(project.GetFixedTimeStep(), 1.0f / 60.0f, 1.0e-6f);
    EXPECT_TRUE(project.GetAutoHotReload());

    project.SetFixedTimeStep(1.0f / 30.0f);
    project.SetAutoHotReload(false);
    ASSERT_TRUE(project.Save());
    Serialization::JsonDocument saved;
    ASSERT_TRUE(Serialization::LoadJsonFile(directory / Runtime::Project::FileName, saved));
    EXPECT_EQ(Serialization::FindMember(saved, "settings"), nullptr);
    EXPECT_EQ(Serialization::GetString(saved, "engineVersion"), Core::EngineVersion);

    Runtime::Project reopened;
    ASSERT_TRUE(Tests::Succeeded(reopened.Open(directory)));
    EXPECT_EQ(reopened.GetName(), "ArenaDemo");
    EXPECT_NEAR(reopened.GetFixedTimeStep(), 1.0f / 30.0f, 1.0e-6f);
    EXPECT_FALSE(reopened.GetAutoHotReload());
    EXPECT_EQ(reopened.GetStartupLevel(), project.GetStartupLevel());
    std::filesystem::remove_all(directory);
}

TEST(ProjectFileTests, CreatedProjectUsesSanitizedModuleName)
{
    std::filesystem::path directory = Tests::MakeTempDirectory("Create");
    ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(directory, "My Game 2")));
    Runtime::Project project;
    ASSERT_TRUE(Tests::Succeeded(project.Open(directory)));
    EXPECT_EQ(project.GetName(), "My Game 2");
    EXPECT_EQ(project.GetGameModuleName(), "MyGame2");
    EXPECT_FALSE(project.GetStartupLevel().IsValid());
    std::filesystem::remove_all(directory);
}

TEST(ProjectFileTests, GameManifestRoundTripsAndReadsOldFiles)
{
    std::filesystem::path directory = Tests::MakeTempDirectory("Manifest");
    Core::FileSystem::WriteText(directory / "Old.json", R"({ "name": "Arena", "gameModule": "ArenaDemo", "startupLevel": "8660f0967eb8f80adf88b2b3281c4293", "fixedTimeStep": 0.02 })");
    Runtime::GameManifest manifest;
    ASSERT_TRUE(Tests::Succeeded(manifest.Load(directory / "Old.json")));
    EXPECT_EQ(manifest.name, "Arena");
    EXPECT_EQ(manifest.gameModule, "ArenaDemo");
    EXPECT_NEAR(manifest.fixedTimeStep, 0.02f, 1.0e-6f);

    ASSERT_TRUE(manifest.Save(directory / Runtime::GameManifest::FileName));
    Runtime::GameManifest loaded;
    ASSERT_TRUE(Tests::Succeeded(loaded.Load(directory / Runtime::GameManifest::FileName)));
    EXPECT_EQ(loaded.name, manifest.name);
    EXPECT_EQ(loaded.gameModule, manifest.gameModule);
    EXPECT_EQ(loaded.startupLevel, manifest.startupLevel);
    EXPECT_FLOAT_EQ(loaded.fixedTimeStep, manifest.fixedTimeStep);
    std::filesystem::remove_all(directory);
}

TEST(ProjectFileTests, WindowSettingsReachTheManifest)
{
    std::filesystem::path directory = Tests::MakeTempDirectory("WindowSettings");
    ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(directory, "Windowed")));
    Runtime::Project project;
    ASSERT_TRUE(Tests::Succeeded(project.Open(directory)));
    EXPECT_EQ(project.GetWindowSettings().width, 1280);
    project.SetWindowSettings({ .width = 1600, .height = 100, .resizable = false, .mode = Framework::WindowMode::Fullscreen, .vSync = false });
    ASSERT_TRUE(project.Save());
    Runtime::Project reopened;
    ASSERT_TRUE(Tests::Succeeded(reopened.Open(directory)));
    Runtime::GameManifest manifest;
    manifest.AssignFromProject(reopened);
    ASSERT_TRUE(manifest.Save(directory / Runtime::GameManifest::FileName));
    Runtime::GameManifest loaded;
    ASSERT_TRUE(Tests::Succeeded(loaded.Load(directory / Runtime::GameManifest::FileName)));
    Framework::WindowSettings window = loaded.GetWindowSettings();
    EXPECT_EQ(window.width, 1600);
    EXPECT_EQ(window.height, Framework::WindowSettings::MinHeight);
    EXPECT_FALSE(window.resizable);
    EXPECT_EQ(window.mode, Framework::WindowMode::Fullscreen);
    EXPECT_FALSE(window.vSync);
}
