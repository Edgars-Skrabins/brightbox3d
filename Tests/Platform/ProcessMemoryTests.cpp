#include "Platform/ProcessMemory.h"

#include <gtest/gtest.h>

#include <vector>

using namespace DeimosForge;

TEST(ProcessMemoryTests, GrowsWithTouchedMemory)
{
    constexpr size_t Size = 64 * 1024 * 1024;
    std::optional<Platform::ProcessMemoryUsage> before = Platform::ProcessMemory();
    ASSERT_TRUE(before);
    std::vector<char> touched(Size, 1);
    std::optional<Platform::ProcessMemoryUsage> after = Platform::ProcessMemory();
    ASSERT_TRUE(after);
    EXPECT_GE(after->current, before->current + Size * 9 / 10) << static_cast<int>(touched[Size / 2]);
    EXPECT_GE(after->peak, after->current);
}
