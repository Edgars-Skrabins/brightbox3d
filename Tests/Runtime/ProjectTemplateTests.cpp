#include "Common/TestUtilities.h"
#include "Core/TemplateFile.h"
#include "Runtime/Project.h"
#include "Runtime/ProjectTemplates.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>

using namespace DeimosForge;

TEST(ProjectTemplateTests, PlaceholdersAreReplacedEverywhere)
{
    const Core::TemplateValue values[] = { { "NAME", "Arena" }, { "EMPTY", "" } };
    EXPECT_EQ(Core::RenderTemplateText("@NAME@ and @NAME@@EMPTY@ @OTHER@", values), "Arena and Arena @OTHER@");
}

TEST(ProjectTemplateTests, TheGitIgnoreCoversWhatIsGenerated)
{
    std::optional<std::string> gitIgnore = Runtime::ProjectTemplates::GitIgnore();
    ASSERT_TRUE(gitIgnore);
    EXPECT_EQ(*gitIgnore, "Cache/\nBuild/\nBinaries/\nCMakeLists.txt\n.DS_Store\n");
}

TEST(ProjectTemplateTests, TheBuildFileListsTheAddedPackages)
{
    std::filesystem::path root = Tests::MakeTempDirectory("ProjectTemplate");
    ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(root, "ArenaDemo")));
    Runtime::ProjectPackages packages({
        { .name = "Physics" },
        { .name = "Dialogue", .source = Runtime::PackageSource::Folder, .features = { "Voices" }, .path = "Shared/Dialogue", .version = "1.0.0" }
    });
    ASSERT_TRUE(Tests::Succeeded(packages.Save(root)));
    Runtime::Project project;
    ASSERT_TRUE(Tests::Succeeded(project.Open(root)));

    std::optional<std::string> cmakeLists = Runtime::ProjectTemplates::GameCMakeLists(project, "/Engine/bin/DeimosForgeSDK.cmake");
    ASSERT_TRUE(cmakeLists);
    std::string folder = project.GetRoot().generic_string();
    EXPECT_EQ(*cmakeLists,
        "cmake_minimum_required(VERSION 3.24)\n"
        "project(ArenaDemo LANGUAGES CXX)\n\n"
        "set(DEIMOS_SDK \"/Engine/bin/DeimosForgeSDK.cmake\" CACHE FILEPATH \"\")\n"
        "include(${DEIMOS_SDK})\n"
        "include(${DEIMOS_ENGINE_SOURCE_DIR}/cmake/DeimosGame.cmake)\n\n"
        "deimos_add_game_module(ArenaDemo \"${CMAKE_CURRENT_SOURCE_DIR}/Binaries/Staging\"\n"
        "    PACKAGES DeimosPhysics\n"
        "    SOURCES \"" + folder + "/Scripts\" \"" + folder + "/Shared/Dialogue/Source\" \"" + folder + "/Shared/Dialogue/Features/Voices/Source\")\n");
    EXPECT_NE(cmakeLists->find(Runtime::ProjectTemplates::GeneratedMarker), std::string::npos);
}
