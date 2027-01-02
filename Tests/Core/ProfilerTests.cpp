#include "Core/Profiler.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace DeimosForge::Core;

namespace
{
    constexpr ProfileMarker Outer{ "Outer" };
    constexpr ProfileMarker Inner{ "Inner" };
    constexpr ProfileMarker Other{ "Other" };

    void Spend(std::chrono::microseconds duration)
    {
        auto end = std::chrono::steady_clock::now() + duration;
        while (std::chrono::steady_clock::now() < end)
        {
        }
    }

    void Measure(const ProfileMarker& marker, std::chrono::microseconds duration = {})
    {
        ProfileScope scope(marker);
        Spend(duration);
    }

    class ProfilerTests : public ::testing::Test
    {
    protected:
        void Record()
        {
            m_recorder = std::make_unique<ProfileRecorder>([this](const ProfileFrame& frame) { m_frames.push_back(frame); });
        }

        std::vector<ProfileFrame> m_frames;
        std::unique_ptr<ProfileRecorder> m_recorder;
    };
}

TEST_F(ProfilerTests, NothingIsRecordedWithoutARecorder)
{
    EXPECT_FALSE(Profiler::IsRecording());
    Measure(Outer);
    Profiler::EndFrame();
    Record();
    Profiler::EndFrame();
    ASSERT_EQ(m_frames.size(), 1u);
    EXPECT_TRUE(m_frames[0].nodes.empty());
}

TEST_F(ProfilerTests, NestedScopesFormATreeWithTheirOwnTimes)
{
    Record();
    {
        ProfileScope outer(Outer);
        Spend(std::chrono::microseconds(500));
        Measure(Inner, std::chrono::microseconds(300));
    }
    Measure(Other);
    Profiler::EndFrame();
    ASSERT_EQ(m_frames.size(), 1u);
    const std::vector<ProfileNode>& nodes = m_frames[0].nodes;
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_EQ(nodes[0].name, "Outer");
    EXPECT_EQ(nodes[0].thread, "Main");
    EXPECT_EQ(nodes[1].name, "Other");
    ASSERT_EQ(nodes[0].children.size(), 1u);
    const ProfileNode& inner = nodes[0].children[0];
    EXPECT_EQ(inner.name, "Inner");
    EXPECT_GE(inner.totalMilliseconds, 0.3);
    EXPECT_DOUBLE_EQ(inner.ownMilliseconds, inner.totalMilliseconds);
    EXPECT_GE(nodes[0].ownMilliseconds, 0.5);
    EXPECT_NEAR(nodes[0].ownMilliseconds + inner.totalMilliseconds, nodes[0].totalMilliseconds, 1e-9);
    EXPECT_GE(m_frames[0].cpuMilliseconds, nodes[0].totalMilliseconds);
}

TEST_F(ProfilerTests, RepeatedChildrenAreMergedAndNeverNestedInEachOther)
{
    constexpr int Calls = 10000;
    Record();
    {
        ProfileScope outer(Outer);
        for (int call = 0; call < Calls; ++call)
        {
            Measure(Inner);
            Measure(Other);
        }
    }
    Profiler::EndFrame();
    ASSERT_EQ(m_frames.size(), 1u);
    ASSERT_EQ(m_frames[0].nodes.size(), 1u);
    const std::vector<ProfileNode>& children = m_frames[0].nodes[0].children;
    ASSERT_EQ(children.size(), 2u);
    for (const ProfileNode& child : children)
    {
        EXPECT_EQ(child.calls, Calls);
        EXPECT_TRUE(child.children.empty());
    }
}

TEST_F(ProfilerTests, OtherThreadsAppearUnderTheirName)
{
    Record();
    std::thread([]
    {
        Profiler::NameThread("Loader");
        ProfileScope outer(Outer);
        Measure(Inner);
    }).join();
    Measure(Outer);
    Profiler::EndFrame();
    Profiler::EndFrame();
    ASSERT_EQ(m_frames.size(), 2u);
    const std::vector<ProfileNode>& nodes = m_frames[0].nodes;
    ASSERT_EQ(nodes.size(), 2u);
    const ProfileNode& loader = nodes[0].thread == "Loader" ? nodes[0] : nodes[1];
    EXPECT_EQ(loader.thread, "Loader");
    EXPECT_EQ(loader.children.size(), 1u);
    EXPECT_TRUE(m_frames[1].nodes.empty());
}

TEST_F(ProfilerTests, NamesOutliveTheModuleTheyAreIn)
{
    char name[] = "First";
    Record();
    Measure(ProfileMarker{ name });
    Profiler::KeepNames();
    std::strcpy(name, "Later");
    Measure(ProfileMarker{ name });
    Profiler::EndFrame();
    std::strcpy(name, "Never");
    ASSERT_EQ(m_frames.size(), 1u);
    ASSERT_EQ(m_frames[0].nodes.size(), 2u);
    for (const ProfileNode& node : m_frames[0].nodes)
    {
        EXPECT_TRUE(node.name == "First" || node.name == "Later") << node.name;
    }
}

TEST_F(ProfilerTests, EveryRecorderGetsTheFramesUntilTheLastOneIsGone)
{
    Record();
    int count = 0;
    {
        ProfileRecorder second([&](const ProfileFrame&) { ++count; });
        Profiler::EndFrame();
        m_recorder.reset();
        EXPECT_TRUE(Profiler::IsRecording());
        Profiler::EndFrame();
    }
    EXPECT_EQ(m_frames.size(), 1u);
    EXPECT_EQ(count, 2);
    EXPECT_FALSE(Profiler::IsRecording());
}

TEST_F(ProfilerTests, GpuTimesReachTheirFrame)
{
    Record();
    uint64_t first = Profiler::BeginGpuFrame();
    Profiler::EndFrame();
    uint64_t second = Profiler::BeginGpuFrame();
    Profiler::AddGpuFrame({ .number = second, .milliseconds = 2.0 });
    Profiler::EndFrame();
    EXPECT_TRUE(m_frames.empty()) << "frames are delivered in order";

    Profiler::AddGpuFrame({ .number = first, .milliseconds = 1.5, .passes = { { "Shadows", 0.5 }, { "Lighting", 0.25 }, { "Shadows", 0.125 } } });
    Profiler::EndFrame();
    ASSERT_EQ(m_frames.size(), 3u);
    EXPECT_EQ(m_frames[0].number, first);
    EXPECT_EQ(m_frames[0].gpuMilliseconds, 1.5);
    ASSERT_EQ(m_frames[0].gpuPasses.size(), 2u);
    EXPECT_EQ(m_frames[0].gpuPasses[0].name, "Shadows");
    EXPECT_DOUBLE_EQ(m_frames[0].gpuPasses[0].milliseconds, 0.625);
    EXPECT_EQ(m_frames[1].gpuMilliseconds, 2.0);
    EXPECT_FALSE(m_frames[2].gpuMilliseconds) << "nothing was drawn";
}

TEST_F(ProfilerTests, FramesAreDeliveredWithoutGpuTimesThatNeverCome)
{
    Record();
    uint64_t lost = Profiler::BeginGpuFrame();
    for (uint64_t frame = 0; frame < Profiler::MaxGpuDelay; ++frame)
    {
        Profiler::EndFrame();
    }
    EXPECT_TRUE(m_frames.empty());
    Profiler::EndFrame();
    EXPECT_EQ(m_frames.size(), Profiler::MaxGpuDelay + 1);
    EXPECT_FALSE(m_frames[0].gpuMilliseconds);
    Profiler::AddGpuFrame({ .number = lost, .milliseconds = 1.0 });

    Profiler::BeginGpuFrame();
    Profiler::EndFrame();
    m_frames.clear();
    Profiler::Flush();
    ASSERT_EQ(m_frames.size(), 1u);
    EXPECT_FALSE(m_frames[0].gpuMilliseconds);
}
