#include "Common/TempDirectories.h"

#include <gtest/gtest.h>

#include <fstream>

using namespace BrightBox3D;

TEST(TempDirectoriesTests, DirectoriesAreRemovedWithTheirContent)
{
    std::filesystem::path directory = Tests::TempDirectories::Get().Create("Cleanup");
    std::filesystem::create_directories(directory / "Inner");
    std::ofstream(directory / "Inner" / "File.txt") << "content";
    ASSERT_TRUE(std::filesystem::exists(directory / "Inner" / "File.txt"));
    Tests::TempDirectories::Get().RemoveAll();
    EXPECT_FALSE(std::filesystem::exists(directory));
}

TEST(TempDirectoriesTests, OnlyMarkedDirectoriesAreRemovedByALaterRun)
{
    std::filesystem::path unmarked = Tests::TempDirectories::Get().Create("Unmarked");
    Tests::TempDirectories::RemoveMarked();
    EXPECT_TRUE(std::filesystem::exists(unmarked));
    Tests::TempDirectories::Get().MarkRemaining();
    Tests::TempDirectories::RemoveMarked();
    EXPECT_FALSE(std::filesystem::exists(unmarked));
}
