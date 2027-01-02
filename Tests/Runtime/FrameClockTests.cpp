#include "Runtime/FrameClock.h"

#include <gtest/gtest.h>

#include <chrono>
#include <thread>

using namespace DeimosForge;

TEST(FrameClockTests, FixedFramesIgnoreTheRealTime)
{
    Runtime::FrameClock clock(Runtime::FrameTiming::Fixed);
    EXPECT_EQ(clock.Tick(), 1.0f / 60.0f);
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    EXPECT_EQ(clock.Tick(), 1.0f / 60.0f);
}
