#include "Platform/Shell.h"

#include <gtest/gtest.h>

using namespace DeimosForge::Platform;

TEST(ShellTests, TheApplicationDataDirectoryExists)
{
    EXPECT_TRUE(std::filesystem::is_directory(Shell::ApplicationDataDirectory()));
}
