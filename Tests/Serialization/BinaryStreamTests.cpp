#include "Serialization/BinaryStream.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace DeimosForge::Serialization;

TEST(BinaryStreamTests, HugeLengthsAreRefused)
{
    for (uint64_t length : { std::numeric_limits<uint64_t>::max(), std::numeric_limits<uint64_t>::max() / sizeof(uint32_t) + 2, uint64_t{ 100 } })
    {
        BinaryWriter writer;
        writer.Write(uint32_t{ 7 });
        writer.WriteVarUInt(length);
        writer.Write(uint32_t{ 7 });
        const std::vector<uint8_t>& buffer = writer.GetBuffer();
        uint32_t first = 0;

        BinaryReader strings(buffer.data(), buffer.size());
        std::string text;
        ASSERT_TRUE(strings.Read(first));
        EXPECT_FALSE(strings.ReadString(text)) << length;
        EXPECT_TRUE(strings.Failed());

        BinaryReader vectors(buffer.data(), buffer.size());
        std::vector<uint32_t> values;
        ASSERT_TRUE(vectors.Read(first));
        EXPECT_FALSE(vectors.ReadVector(values)) << length;
        EXPECT_TRUE(vectors.Failed());
    }
}

TEST(BinaryStreamTests, ListsStopAtTheFirstMissingElement)
{
    BinaryWriter writer;
    writer.WriteVarUInt(2);
    writer.Write(uint32_t{ 1 });
    writer.Write(uint32_t{ 2 });
    const std::vector<uint8_t>& buffer = writer.GetBuffer();
    std::vector<uint32_t> values;
    BinaryReader complete(buffer.data(), buffer.size());
    EXPECT_TRUE(complete.ReadList(values, [&](uint32_t& value) { complete.Read(value); }));
    EXPECT_EQ(values, (std::vector<uint32_t>{ 1, 2 }));

    BinaryReader cut(buffer.data(), buffer.size() - 1);
    EXPECT_FALSE(cut.ReadList(values, [&](uint32_t& value) { cut.Read(value); }));

    BinaryWriter huge;
    huge.WriteVarUInt(std::numeric_limits<uint64_t>::max());
    BinaryReader damaged(huge.GetBuffer().data(), huge.GetBuffer().size());
    EXPECT_FALSE(damaged.ReadList(values, [&](uint32_t& value) { damaged.Read(value); }));
    EXPECT_TRUE(values.empty());
}
