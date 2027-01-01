#include "Core/EngineInfo.h"
#include "Core/Version.h"

#include <gtest/gtest.h>

using DeimosForge::Core::Version;

TEST(VersionTests, ReadsThreeNumbersAndIgnoresSuffixes)
{
    EXPECT_EQ(Version::Parse("1.20.3"), (Version{ 1, 20, 3 }));
    EXPECT_EQ(Version::Parse("0.3.0-beta.1"), (Version{ 0, 3, 0 }));
    EXPECT_EQ(Version::Engine().ToString(), DeimosForge::Core::EngineVersion);
}

TEST(VersionTests, RejectsAnythingElse)
{
    for (const char* text : { "", "1", "1.2", "1.2.3.4", "1.2.x", "a.b.c", "1..2", "-1.2.3", "99999999999.0.0", " 1.2.3" })
    {
        EXPECT_FALSE(Version::Parse(text)) << text;
    }
}

TEST(VersionTests, ComparesByNumberAndIgnoresPatchForCompatibility)
{
    EXPECT_LT((Version{ 0, 9, 0 }), (Version{ 0, 10, 0 }));
    EXPECT_TRUE((Version{ 0, 2, 0 }).IsCompatibleWith({ 0, 2, 7 }));
    EXPECT_FALSE((Version{ 0, 2, 0 }).IsCompatibleWith({ 0, 3, 0 }));
    EXPECT_FALSE((Version{ 0, 2, 0 }).IsCompatibleWith({ 1, 2, 0 }));
}
