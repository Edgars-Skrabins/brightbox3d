#include "Rendering/DebugDraw.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using Rendering::DebugDraw;

TEST(DebugDrawTests, TimedSphereIsDrawnUntilItsDurationEnds)
{
    DebugDraw::Clear();
    DebugDraw::Sphere({}, 1.0f, Math::Color::White(), 1.0f);
    EXPECT_TRUE(DebugDraw::GetDepthTested().empty());

    DebugDraw::Advance(0.6f);
    EXPECT_FALSE(DebugDraw::GetDepthTested().empty());
    DebugDraw::Clear();
    DebugDraw::Advance(0.6f);
    EXPECT_FALSE(DebugDraw::GetDepthTested().empty());
    DebugDraw::Clear();
    DebugDraw::Advance(0.6f);
    EXPECT_TRUE(DebugDraw::GetDepthTested().empty());
}
