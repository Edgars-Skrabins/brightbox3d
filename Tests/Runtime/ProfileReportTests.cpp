#include "Common/TestUtilities.h"
#include "Runtime/ProfileReport.h"
#include "Runtime/ProfileReportSchema.h"
#include "Serialization/Json.h"

#include <gtest/gtest.h>

#include <optional>

using namespace DeimosForge;
using Runtime::ProfileReport;
namespace Schema = Runtime::ProfileReportSchema;

namespace
{
    Core::ProfileFrame Frame(double cpuMilliseconds, std::optional<double> gpuMilliseconds = std::nullopt)
    {
        return { .cpuMilliseconds = cpuMilliseconds, .gpuMilliseconds = gpuMilliseconds };
    }

    Core::ProfileNode Node(const char* name, double milliseconds, int calls = 1, std::vector<Core::ProfileNode> children = {})
    {
        return { .name = name, .thread = "Main", .totalMilliseconds = milliseconds, .ownMilliseconds = milliseconds, .calls = calls, .children = std::move(children) };
    }

    class ProfileReportTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            for (int frame = 0; frame < ProfileReport::WarmupFrames; ++frame)
            {
                m_report.AddFrame(Frame(1000.0, 1000.0));
                m_report.AddStatistics({ .drawCalls = 1000 });
            }
        }

        Serialization::JsonDocument Save()
        {
            std::filesystem::path path = Tests::MakeTempDirectory("ProfileReport") / "profile.json";
            EXPECT_TRUE(m_report.Save(path, { .device = "Test device", .level = "Levels/Test.level" }));
            Serialization::JsonDocument document;
            EXPECT_TRUE(Tests::Succeeded(Serialization::LoadJsonFile(path, document)));
            return document;
        }

        ProfileReport m_report;
    };
}

TEST_F(ProfileReportTests, TimesAreSummarizedWithoutTheFirstFrames)
{
    for (int milliseconds = 20; milliseconds > 0; --milliseconds)
    {
        m_report.AddFrame(Frame(milliseconds));
        m_report.AddStatistics({ .drawCalls = static_cast<uint32_t>(milliseconds) });
    }
    Serialization::JsonDocument document = Save();
    EXPECT_EQ(document[Schema::Frames].GetInt(), 20);
    const Serialization::JsonValue& cpu = document[Schema::Cpu];
    EXPECT_DOUBLE_EQ(cpu[Schema::Mean].GetDouble(), 10.5);
    EXPECT_DOUBLE_EQ(cpu[Schema::Median].GetDouble(), 10.5);
    EXPECT_DOUBLE_EQ(cpu[Schema::Percentile95].GetDouble(), 19.0);
    EXPECT_DOUBLE_EQ(cpu[Schema::Max].GetDouble(), 20.0);
    EXPECT_DOUBLE_EQ(document[Schema::WorstFrame][Schema::Cpu].GetDouble(), 20.0);
    EXPECT_DOUBLE_EQ(document[Schema::Statistics]["drawCalls"].GetDouble(), 10.5);
}

TEST_F(ProfileReportTests, ScopesAreSortedByTheirMeanOverAllFrames)
{
    Core::ProfileFrame first = Frame(10.0);
    first.nodes = { Node("Rare", 6.0), Node("Update", 4.0, 1, { Node("Enemy", 3.0, 200) }) };
    Core::ProfileFrame second = Frame(5.0);
    second.nodes = { Node("Update", 5.0, 1, { Node("Enemy", 4.0, 100) }) };
    m_report.AddFrame(first);
    m_report.AddFrame(second);
    Serialization::JsonDocument document = Save();
    const Serialization::JsonValue& scopes = document[Schema::Scopes];
    ASSERT_EQ(scopes.Size(), 3u);
    EXPECT_STREQ(scopes[0][Schema::Path].GetString(), "Update");
    EXPECT_STREQ(scopes[1][Schema::Path].GetString(), "Update/Enemy");
    EXPECT_DOUBLE_EQ(scopes[1][Schema::Mean].GetDouble(), 3.5);
    EXPECT_DOUBLE_EQ(scopes[1][Schema::Calls].GetDouble(), 150.0);
    EXPECT_STREQ(scopes[2][Schema::Path].GetString(), "Rare");
    EXPECT_DOUBLE_EQ(scopes[2][Schema::Mean].GetDouble(), 3.0) << "a frame without the scope counts as 0";
    EXPECT_STREQ(document[Schema::WorstFrame][Schema::Scopes][0][Schema::Path].GetString(), "Rare");
}

TEST_F(ProfileReportTests, FramesWithoutGpuTimesAreNotCountedAsZero)
{
    Core::ProfileFrame measured = Frame(1.0, 4.0);
    measured.gpuPasses = { { "Shadows", 2.0 } };
    m_report.AddFrame(measured);
    m_report.AddFrame(Frame(1.0));
    Serialization::JsonDocument document = Save();
    EXPECT_DOUBLE_EQ(document[Schema::Gpu][Schema::Mean].GetDouble(), 4.0);
    ASSERT_EQ(document[Schema::GpuPasses].Size(), 1u);
    EXPECT_DOUBLE_EQ(document[Schema::GpuPasses][0][Schema::Mean].GetDouble(), 2.0);
}

TEST_F(ProfileReportTests, AMissingGpuTimeLeavesItsKeyOut)
{
    m_report.AddFrame(Frame(1.0));
    EXPECT_FALSE(Save().HasMember(Schema::Gpu));
}
