#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Level/Level.h"
#include "Level/LevelTestTypes.h"
#include "Reflection/GameErrors.h"
#include "Reflection/TypeRegistry.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

using namespace DeimosForge;
using Level::LevelObject;
using Level::LevelTimers;
using Level::TimerHandle;

namespace
{
    constexpr float FrameTime = 0.1f;

    class LevelTimerTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_owner = *m_level.CreateObject(LevelObject::StaticType());
            m_level.BeginPlay();
        }

        void TearDown() override
        {
            m_level.EndPlay();
            Reflection::GameErrors::Take();
        }

        void RunFrames(int count)
        {
            for (int frame = 0; frame < count; ++frame)
            {
                m_level.Update(FrameTime);
            }
        }

        std::function<void()> Record(const std::string& name)
        {
            return [this, name] { m_calls.push_back(name); };
        }

        Level::Level m_level;
        LevelTimers& m_timers = m_level.GetTimers();
        LevelObject* m_owner = nullptr;
        std::vector<std::string> m_calls;
    };
}

TEST_F(LevelTimerTests, RunOnceInOrderOfTime)
{
    m_timers.After(*m_owner, 0.38f, Record("late"));
    m_timers.After(*m_owner, 0.15f, Record("second"));
    m_timers.After(*m_owner, 0.12f, Record("first"));
    RunFrames(1);
    EXPECT_TRUE(m_calls.empty());
    RunFrames(1);
    EXPECT_EQ(m_calls, (std::vector<std::string>{ "first", "second" }));
    RunFrames(8);
    EXPECT_EQ(m_calls, (std::vector<std::string>{ "first", "second", "late" }));
}

TEST_F(LevelTimerTests, RepeatingKeepsItsRhythmAfterASlowFrame)
{
    m_timers.Every(*m_owner, 0.1f, Record("tick"));
    m_level.Update(0.05f);
    EXPECT_EQ(m_calls.size(), 0u);
    m_level.Update(0.24f);
    EXPECT_EQ(m_calls.size(), 1u);
    m_level.Update(0.005f);
    EXPECT_EQ(m_calls.size(), 1u);
    m_level.Update(0.01f);
    EXPECT_EQ(m_calls.size(), 2u);
}

TEST_F(LevelTimerTests, FollowPauseAndTimeScale)
{
    m_timers.After(*m_owner, 0.35f, Record("done"));
    m_level.SetPaused(true);
    RunFrames(10);
    m_level.SetPaused(false);
    EXPECT_TRUE(m_calls.empty());
    m_level.SetTimeScale(2.0f);
    RunFrames(1);
    EXPECT_TRUE(m_calls.empty());
    RunFrames(1);
    EXPECT_EQ(m_calls.size(), 1u);
}

TEST_F(LevelTimerTests, CancelAlsoWorksFromACallback)
{
    TimerHandle cancelled = m_timers.After(*m_owner, 0.05f, Record("cancelled"));
    m_timers.Cancel(cancelled);
    TimerHandle repeating = 0;
    repeating = m_timers.Every(*m_owner, 0.05f, [&]
    {
        m_calls.push_back("once");
        m_timers.Cancel(repeating);
    });
    TimerHandle later = 0;
    m_timers.After(*m_owner, 0.06f, [&] { m_timers.Cancel(later); });
    later = m_timers.After(*m_owner, 0.07f, Record("later"));
    RunFrames(3);
    EXPECT_EQ(m_calls, std::vector<std::string>{ "once" });
    EXPECT_EQ(m_timers.GetCount(), 0u);
}

TEST_F(LevelTimerTests, AreGoneWithTheirOwner)
{
    LevelObject* destroyed = *m_level.CreateObject(LevelObject::StaticType());
    auto* component = *destroyed->AddComponent<Tests::RecordingComponent>();
    auto* rules = m_level.CreateEngineObject<Tests::TestRules>();
    LevelObject* removed = *m_level.CreateObject(LevelObject::StaticType());
    m_timers.After(*destroyed, 0.15f, Record("object"));
    m_timers.After(*component, 0.15f, Record("component"));
    m_timers.After(*rules, 0.15f, Record("engine object"));
    m_timers.After(*removed, 0.15f, Record("removed"));
    destroyed->Destroy();
    m_level.DestroyEngineObject(rules);
    m_level.DestroyObjectImmediate(removed);
    m_timers.After(*destroyed, 0.0f, Record("after destroying"));
    RunFrames(3);
    EXPECT_TRUE(m_calls.empty());
    EXPECT_EQ(m_timers.GetCount(), 0u);
}

TEST_F(LevelTimerTests, ACallbackMayDestroyTheOwner)
{
    LevelObject* destroyed = *m_level.CreateObject(LevelObject::StaticType());
    auto* component = *destroyed->AddComponent<Tests::RecordingComponent>();
    m_timers.Every(*component, 0.05f, [&]
    {
        m_calls.push_back("destroy");
        destroyed->Destroy();
    });
    m_timers.After(*component, 0.06f, Record("component"));
    RunFrames(3);
    EXPECT_EQ(m_calls, std::vector<std::string>{ "destroy" });
    EXPECT_EQ(m_timers.GetCount(), 0u);
}

TEST_F(LevelTimerTests, AnExceptionDisablesTheOwnerAndRemovesItsTimers)
{
    LevelObject* healthy = *m_level.CreateObject(LevelObject::StaticType());
    m_timers.Every(*m_owner, 0.05f, [&]
    {
        m_calls.push_back("broken");
        throw std::runtime_error("broken on purpose");
    });
    m_timers.After(*m_owner, 0.15f, Record("owner"));
    m_timers.After(*healthy, 0.15f, Record("healthy"));
    RunFrames(3);
    EXPECT_EQ(m_calls, (std::vector<std::string>{ "broken", "healthy" }));
    EXPECT_TRUE(m_owner->HasFailed());
    EXPECT_EQ(m_timers.GetCount(), 0u);
    std::vector<Reflection::GameError> errors = Reflection::GameErrors::Take();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0].callback, Reflection::GameCallback::Timer);
    EXPECT_EQ(errors[0].object.id, m_owner->GetId());
}

TEST_F(LevelTimerTests, ATimerMadeInATimerRunsInTheNextFrame)
{
    m_timers.After(*m_owner, 0.0f, [&]
    {
        m_calls.push_back("outer");
        m_timers.After(*m_owner, 0.0f, Record("inner"));
    });
    RunFrames(1);
    EXPECT_EQ(m_calls, std::vector<std::string>{ "outer" });
    RunFrames(1);
    EXPECT_EQ(m_calls, (std::vector<std::string>{ "outer", "inner" }));
}

TEST_F(LevelTimerTests, UnloadingAModuleDropsThemWithOneWarning)
{
    m_timers.After(*m_owner, 0.05f, Record("old code"));
    m_timers.Every(*m_owner, 0.05f, Record("old code"));
    Reflection::TypeRegistry::OnModuleUnloading().Broadcast("Game");
    RunFrames(3);
    EXPECT_TRUE(m_calls.empty());
    int warnings = 0;
    Core::Log::ForEach([&](const Core::LogEntry& entry) { warnings += entry.message == Core::Text(Core::EngineText::TimersDropped, 2) ? 1 : 0; });
    EXPECT_EQ(warnings, 1);
}

TEST(LevelTimerWithoutGameTests, NothingIsStartedWhileNoGameRuns)
{
    Level::Level level;
    LevelObject* owner = *level.CreateObject(LevelObject::StaticType());
    EXPECT_EQ(level.GetTimers().After(*owner, 1.0f, [] {}), 0u);
    EXPECT_EQ(level.GetTimers().GetCount(), 0u);
}
