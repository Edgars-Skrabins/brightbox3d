#include "Rendering/DebugDraw.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using Rendering::DebugDraw;

TEST(DebugDrawTests, TimedSphereIsDrawnUntilItsDurationEnds)
{
    DebugDraw::Clear();
    DebugDraw::Sphere({}, 1.0f, Math::Color::White(), 1.0f);
    EXPECT_TRUE(DebugDraw::GetLines(Rendering::LineVisibility::EveryView, Rendering::DepthTest::On).empty());

    DebugDraw::Advance(0.6f);
    EXPECT_FALSE(DebugDraw::GetLines(Rendering::LineVisibility::EveryView, Rendering::DepthTest::On).empty());
    DebugDraw::Clear();
    DebugDraw::Advance(0.6f);
    EXPECT_FALSE(DebugDraw::GetLines(Rendering::LineVisibility::EveryView, Rendering::DepthTest::On).empty());
    DebugDraw::Clear();
    DebugDraw::Advance(0.6f);
    EXPECT_TRUE(DebugDraw::GetLines(Rendering::LineVisibility::EveryView, Rendering::DepthTest::On).empty());
}
