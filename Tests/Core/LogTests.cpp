#include "Core/Log.h"

#include <gtest/gtest.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace DeimosForge::Core;

namespace
{
    class LogTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            Log::SetEcho(false);
            Log::Clear();
        }

        void TearDown() override
        {
            Log::SetListener({});
            Log::Clear();
            Log::SetEcho(true);
        }
    };
}

TEST_F(LogTests, ShortcutsAndDefaultWriteAreTaggedEngine)
{
    Log::Info("info");
    Log::Warning("warning");
    Log::Error("error");
    Log::Write(LogLevel::Info, "default");
    std::vector<LogSource> sources;
    Log::ForEach([&](const LogEntry& entry) { sources.push_back(entry.source); });
    ASSERT_EQ(sources.size(), 4u);
    for (LogSource source : sources)
    {
        EXPECT_EQ(source, LogSource::Engine);
    }
}

TEST_F(LogTests, GameEntriesKeepCategoryFileAndLine)
{
    Log::Write(LogLevel::Warning, "careful", LogSource::Game, LogCategory::Game, "Player.cpp", 42);
    LogEntry found;
    Log::ForEach([&](const LogEntry& entry) { found = entry; });
    EXPECT_EQ(found.source, LogSource::Game);
    EXPECT_EQ(found.level, LogLevel::Warning);
    EXPECT_EQ(found.message, "careful");
    EXPECT_EQ(found.category, LogCategory::Game);
    EXPECT_EQ(found.file, "Player.cpp");
    EXPECT_EQ(found.line, 42);
}

TEST_F(LogTests, CountsAreKeptPerSourceAndLevel)
{
    Log::Write(LogLevel::Info, "a", LogSource::Game);
    Log::Write(LogLevel::Info, "b", LogSource::Game);
    Log::Write(LogLevel::Error, "c", LogSource::Game);
    Log::Write(LogLevel::Warning, "d", LogSource::Engine);
    Log::Write(LogLevel::Info, "e", LogSource::Engine);

    EXPECT_EQ(Log::Count(LogLevel::Info, LogSource::Game), 2);
    EXPECT_EQ(Log::Count(LogLevel::Warning, LogSource::Game), 0);
    EXPECT_EQ(Log::Count(LogLevel::Error, LogSource::Game), 1);
    EXPECT_EQ(Log::Count(LogLevel::Warning, LogSource::Engine), 1);
    EXPECT_EQ(Log::Count(LogSource::Game), 3);
    EXPECT_EQ(Log::Count(LogSource::Engine), 2);
    EXPECT_TRUE(Log::HasErrors(LogSource::Game));
    EXPECT_FALSE(Log::HasErrors(LogSource::Engine));

    Log::Write(LogLevel::Error, "f", LogSource::Engine);
    EXPECT_TRUE(Log::HasErrors(LogSource::Engine));
}

TEST_F(LogTests, ClearResetsEveryCount)
{
    Log::Write(LogLevel::Error, "a", LogSource::Game);
    Log::Write(LogLevel::Warning, "b", LogSource::Engine);
    uint64_t revision = Log::Revision();
    Log::Clear();

    EXPECT_GT(Log::Revision(), revision);
    EXPECT_EQ(Log::Count(LogSource::Game), 0);
    EXPECT_EQ(Log::Count(LogSource::Engine), 0);
    EXPECT_FALSE(Log::HasErrors(LogSource::Game));
    int entries = 0;
    Log::ForEach([&](const LogEntry&) { ++entries; });
    EXPECT_EQ(entries, 0);
}

TEST_F(LogTests, TotalErrorsSurviveClearingAndOverflow)
{
    constexpr uint64_t MoreThanTheLimit = 10050;
    uint64_t before = Log::TotalErrors();
    Log::Error("first");
    Log::Clear();
    Log::Warning("not counted");
    EXPECT_EQ(Log::TotalErrors(), before + 1);
    for (uint64_t i = 0; i < MoreThanTheLimit; ++i)
    {
        Log::Error("many");
    }
    EXPECT_EQ(Log::TotalErrors(), before + 1 + MoreThanTheLimit);
}

TEST_F(LogTests, ListenerSeesEveryEntryAndMayLog)
{
    std::vector<std::string> heard;
    Log::SetListener([&](const LogEntry& entry)
    {
        heard.push_back(entry.message);
        if (entry.message == "question")
        {
            Log::Info("answer");
        }
    });
    Log::Info("question");
    Log::Write(LogLevel::Error, "problem", LogSource::Game, LogCategory::Game, "Hero.cpp", 3);
    Log::SetListener({});
    Log::Info("unheard");
    EXPECT_EQ(heard, (std::vector<std::string>{ "question", "answer", "problem" }));
}

TEST_F(LogTests, ThreadsMayLogWhileTheListenerChanges)
{
    constexpr int ThreadCount = 4;
    constexpr int EntriesPerThread = 2000;
    uint64_t before = Log::TotalErrors();
    std::atomic<int> running = ThreadCount;
    std::vector<std::thread> threads;
    for (int i = 0; i < ThreadCount; ++i)
    {
        threads.emplace_back([&]
        {
            for (int entry = 0; entry < EntriesPerThread; ++entry)
            {
                Log::Error("from a thread");
            }
            --running;
        });
    }
    auto heard = std::make_shared<std::atomic<int>>(0);
    while (running > 0)
    {
        Log::SetListener([heard](const LogEntry&) { ++*heard; });
        Log::SetListener({});
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    EXPECT_EQ(Log::TotalErrors(), before + ThreadCount * EntriesPerThread);
}
