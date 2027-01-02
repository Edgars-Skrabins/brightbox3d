#include "Common/TestUtilities.h"
#include "Core/Log.h"
#include "Runtime/RunReport.h"
#include "Runtime/RunReportSchema.h"
#include "Serialization/Json.h"

#include <gtest/gtest.h>

#include <atomic>
#include <optional>
#include <thread>

using namespace DeimosForge;
using Core::Log;
using Runtime::RunReport;
namespace Schema = Runtime::RunReportSchema;

namespace
{
    class RunReportTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            Log::SetEcho(false);
            m_root = std::filesystem::canonical(Tests::MakeTempDirectory("RunReport"));
            m_path = m_root / "results.json";
        }

        void TearDown() override
        {
            Log::Clear();
            Log::SetEcho(true);
        }

        void Read()
        {
            ASSERT_TRUE(Tests::Succeeded(Serialization::LoadJsonFile(m_path, m_json)));
        }

        std::filesystem::path m_root;
        std::filesystem::path m_path;
        Serialization::JsonDocument m_json;
    };
}

TEST_F(RunReportTests, FileSaysUnfinishedUntilTheRunEnds)
{
    RunReport report(m_path);
    ASSERT_NO_FATAL_FAILURE(Read());
    EXPECT_FALSE(m_json[Schema::Finished].GetBool());
    EXPECT_FALSE(m_json[Schema::Succeeded].GetBool());

    report.SetProject("Arena", m_root);
    report.CountFrame();
    report.CountFrame();
    report.AddScreenshot(m_root / "Shots" / "shot.png");
    EXPECT_EQ(report.Finish(), 0);
    ASSERT_NO_FATAL_FAILURE(Read());
    EXPECT_TRUE(m_json[Schema::Finished].GetBool());
    EXPECT_TRUE(m_json[Schema::Succeeded].GetBool());
    EXPECT_EQ(m_json[Schema::ExitCode].GetInt(), 0);
    EXPECT_EQ(m_json[Schema::Frames].GetInt(), 2);
    EXPECT_STREQ(m_json[Schema::Project].GetString(), "Arena");
    EXPECT_STREQ(m_json[Schema::Program].GetString(), "DeimosTests");
    ASSERT_EQ(m_json[Schema::Screenshots].Size(), 1u);
    EXPECT_STREQ(m_json[Schema::Screenshots][0].GetString(), "Shots/shot.png");
}

TEST_F(RunReportTests, AnErrorFailsTheRunWithItsLocation)
{
    Log::Error("before the run");
    RunReport report(m_path);
    report.SetProject("Arena", m_root);
    Log::Write(Core::LogLevel::Error, "expected ';'", Core::LogSource::Game, Core::LogCategory::Compiler, (m_root / "Scripts" / "Hero.cpp").string(), 12);
    Log::Clear();
    EXPECT_EQ(report.Finish(), 1);
    ASSERT_NO_FATAL_FAILURE(Read());
    EXPECT_FALSE(m_json[Schema::Succeeded].GetBool());
    EXPECT_EQ(m_json[Schema::ExitCode].GetInt(), 1);
    ASSERT_EQ(m_json[Schema::Errors].Size(), 1u);
    const Serialization::JsonValue& error = m_json[Schema::Errors][0];
    EXPECT_STREQ(error[Schema::Message].GetString(), "expected ';'");
    EXPECT_STREQ(error[Schema::Category].GetString(), "Compiler");
    EXPECT_STREQ(error[Schema::Source].GetString(), "Game");
    EXPECT_STREQ(error[Schema::File].GetString(), "Scripts/Hero.cpp");
    EXPECT_EQ(error[Schema::Line].GetInt(), 12);
}

TEST_F(RunReportTests, WarningsAndGameLogAreKeptWithoutFailing)
{
    RunReport report(m_path);
    Log::Warning("look at this");
    Log::Write(Core::LogLevel::Info, "Hero landed", Core::LogSource::Game, Core::LogCategory::Game, "Hero.cpp", 30);
    EXPECT_EQ(report.Finish(), 0);
    ASSERT_NO_FATAL_FAILURE(Read());
    EXPECT_EQ(m_json[Schema::Errors].Size(), 0u);
    ASSERT_EQ(m_json[Schema::Warnings].Size(), 1u);
    ASSERT_EQ(m_json[Schema::GameLog].Size(), 1u);
    EXPECT_STREQ(m_json[Schema::GameLog][0][Schema::Message].GetString(), "Hero landed");
    EXPECT_STREQ(m_json[Schema::GameLog][0][Schema::Level].GetString(), "Info");
}

TEST_F(RunReportTests, EntriesOverTheLimitAreCounted)
{
    RunReport report(m_path);
    for (int i = 0; i < 1005; ++i)
    {
        Log::Warning("again");
    }
    report.Finish();
    ASSERT_NO_FATAL_FAILURE(Read());
    EXPECT_EQ(m_json[Schema::Warnings].Size(), 1000u);
    EXPECT_EQ(m_json[Schema::OmittedEntries].GetInt(), 5);
}

TEST_F(RunReportTests, ACrashKeepsItsExitCode)
{
    RunReport report(m_path);
    EXPECT_EQ(report.Finish(3), 3);
    ASSERT_NO_FATAL_FAILURE(Read());
    EXPECT_TRUE(m_json[Schema::Finished].GetBool());
    EXPECT_FALSE(m_json[Schema::Succeeded].GetBool());
    EXPECT_EQ(m_json[Schema::ExitCode].GetInt(), 3);
}

TEST_F(RunReportTests, ResultsThatCannotBeWrittenFailTheRun)
{
    std::filesystem::create_directories(m_path);
    RunReport report(m_path);
    EXPECT_EQ(report.Finish(), 1);
}

TEST_F(RunReportTests, ReportsMayEndWhileThreadsLog)
{
    std::atomic<bool> stop = false;
    std::thread logger([&]
    {
        while (!stop)
        {
            Log::Warning("from a thread");
        }
    });
    for (int i = 0; i < 200; ++i)
    {
        std::optional<RunReport> report(std::in_place, std::filesystem::path());
        std::this_thread::yield();
    }
    stop = true;
    logger.join();
}
