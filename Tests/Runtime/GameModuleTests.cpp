#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Runtime/GameModule.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

using namespace DeimosForge;

TEST(GameModuleTests, CopiesOfFinishedProcessesAreRemoved)
{
    std::filesystem::path root = Tests::MakeTempDirectory("ModuleCopies");
    std::filesystem::path library = root / "My_Game.dll";
    std::filesystem::path copies = root / "Copies";
    std::filesystem::create_directories(copies);
    auto write = [&](const std::string& name)
    {
        std::filesystem::path path = copies / name;
        EXPECT_TRUE(Core::FileSystem::WriteText(path, "copy"));
        return path;
    };
    ASSERT_TRUE(Core::FileSystem::WriteText(library, "not a library"));
    std::filesystem::path abandoned = write("My_Game_2147483644_1.dll");
    std::filesystem::path running = write("My_Game_" + std::to_string(Core::Process::CurrentId()) + "_7.dll");
    std::filesystem::path otherGame = write("Other_2147483644_1.dll");
    std::filesystem::path unrelated = write("My_Game_notes.txt");

    Runtime::GameModule module;
    EXPECT_FALSE(module.Load(library, "My_Game", copies));
    EXPECT_FALSE(std::filesystem::exists(abandoned));
    EXPECT_TRUE(std::filesystem::exists(running));
    EXPECT_TRUE(std::filesystem::exists(otherGame));
    EXPECT_TRUE(std::filesystem::exists(unrelated));
}
