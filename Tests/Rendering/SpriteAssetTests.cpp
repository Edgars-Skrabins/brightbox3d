#include "Rendering/SortingLayers.h"
#include "Rendering/SpriteAnimation.h"
#include "Rendering/SpriteSheet.h"

#include <gtest/gtest.h>

using namespace BrightBox3D;
using namespace BrightBox3D::Rendering;

TEST(SpriteSheetTests, SingleUsesTheWholeTexture)
{
    SpriteSheet sheet;
    std::optional<SpriteFrame> frame = sheet.GetFrame(0, { 64.0f, 48.0f });
    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->size, Math::Vector2(64.0f, 48.0f));
    EXPECT_FALSE(sheet.GetFrame(1, { 64.0f, 48.0f }));
    EXPECT_FALSE(sheet.GetFrame(-1, { 64.0f, 48.0f }));
}

TEST(SpriteSheetTests, GridCountsRowsFromTheTopWithMarginAndSpacing)
{
    SpriteSheet sheet;
    sheet.m_slicing = SpriteSlicing::Grid;
    sheet.m_cellSize = { 16.0f, 16.0f };
    sheet.m_margin = { 1.0f, 1.0f };
    sheet.m_spacing = { 2.0f, 2.0f };
    Math::Vector2 texture(55.0f, 37.0f);
    EXPECT_EQ(sheet.GetColumns(texture), 3);
    EXPECT_EQ(sheet.GetFrameCount(texture), 6);
    std::optional<SpriteFrame> frame = sheet.GetFrame(4, texture);
    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->position, Math::Vector2(19.0f, 19.0f));
}

TEST(SpriteSheetTests, InvalidGridsAndRectanglesGiveNoFrames)
{
    SpriteSheet sheet;
    sheet.m_slicing = SpriteSlicing::Grid;
    sheet.m_cellSize = { 0.0f, -4.0f };
    EXPECT_EQ(sheet.GetFrameCount({ 64.0f, 64.0f }), 0);
    sheet.m_cellSize = { 128.0f, 128.0f };
    EXPECT_EQ(sheet.GetFrameCount({ 64.0f, 64.0f }), 0);
    sheet.m_cellSize = { 32.0f, 32.0f };
    sheet.m_spacing = { -32.0f, -32.0f };
    EXPECT_EQ(sheet.GetFrameCount({ 64.0f, 64.0f }), 0);
    sheet.m_slicing = SpriteSlicing::Custom;
    sheet.m_rectangles = { { 0.0f, 0.0f, 16.0f, 16.0f }, { 60.0f, 0.0f, 16.0f, 16.0f }, { 0.0f, 0.0f, 0.0f, 4.0f } };
    EXPECT_TRUE(sheet.GetFrame(0, { 64.0f, 64.0f }));
    EXPECT_FALSE(sheet.GetFrame(1, { 64.0f, 64.0f }));
    EXPECT_FALSE(sheet.GetFrame(2, { 64.0f, 64.0f }));
}

TEST(SpriteSheetTests, FindsFramesByName)
{
    SpriteSheet sheet;
    sheet.m_frameNames = { "Idle", "Run" };
    EXPECT_EQ(sheet.FindFrame("Run"), 1);
    EXPECT_EQ(sheet.FindFrame("Fly"), -1);
}

TEST(SpriteAnimationTests, LoopsAndRespectsDurations)
{
    SpriteAnimation animation;
    animation.m_framesPerSecond = 10.0f;
    animation.m_frames = { 5, 6, 7 };
    animation.m_durations = { 0.0f, 0.3f };
    EXPECT_NEAR(animation.GetLength(), 0.5f, 1e-5f);
    EXPECT_EQ(animation.Sample(0.05f).frame, 5);
    EXPECT_EQ(animation.Sample(0.35f).frame, 6);
    EXPECT_EQ(animation.Sample(0.45f).frame, 7);
    EXPECT_EQ(animation.Sample(0.55f).frame, 5);
    EXPECT_FALSE(animation.Sample(100.0f).isFinished);
}

TEST(SpriteAnimationTests, OnceStopsOnTheLastFrame)
{
    SpriteAnimation animation;
    animation.m_playback = SpritePlayback::Once;
    animation.m_framesPerSecond = 10.0f;
    animation.m_frames = { 1, 2 };
    EXPECT_FALSE(animation.Sample(0.15f).isFinished);
    SpriteAnimationSample last = animation.Sample(5.0f);
    EXPECT_EQ(last.frame, 2);
    EXPECT_TRUE(last.isFinished);
}

TEST(SpriteAnimationTests, PingPongDoesNotRepeatTheEnds)
{
    SpriteAnimation animation;
    animation.m_playback = SpritePlayback::PingPong;
    animation.m_framesPerSecond = 1.0f;
    animation.m_frames = { 0, 1, 2 };
    const int32_t expected[] = { 0, 1, 2, 1, 0, 1 };
    for (int step = 0; step < 6; ++step)
    {
        EXPECT_EQ(animation.Sample(static_cast<float>(step) + 0.5f).frame, expected[step]) << step;
    }
}

TEST(SpriteAnimationTests, EmptyAndZeroSpeedAreSafe)
{
    SpriteAnimation animation;
    EXPECT_TRUE(animation.Sample(1.0f).isFinished);
    animation.m_frames = { 3 };
    animation.m_framesPerSecond = 0.0f;
    EXPECT_EQ(animation.Sample(1000.0f).frame, 3);
    EXPECT_EQ(animation.Sample(-5.0f).frame, 3);
}

TEST(SortingLayerTests, DefaultLayerAlwaysExistsAndUnknownLayersUseIt)
{
    SortingLayers& layers = SortingLayers::Get();
    layers.SetLayers({ { 4, "Back" }, { SortingLayers::DefaultId, "Default" }, { 9, "Front" } });
    EXPECT_LT(layers.GetOrder(4), layers.GetOrder(SortingLayers::DefaultId));
    EXPECT_LT(layers.GetOrder(SortingLayers::DefaultId), layers.GetOrder(9));
    EXPECT_EQ(layers.GetOrder(77), layers.GetOrder(SortingLayers::DefaultId));
    EXPECT_EQ(layers.GetUnusedId(), 10);
    layers.SetLayers({ { 4, "Back" } });
    EXPECT_NE(layers.Find(SortingLayers::DefaultId), nullptr);
    layers.SetLayers({});
}
