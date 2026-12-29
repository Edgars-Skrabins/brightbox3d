#include "EditorCommandLine.h"
#include "FrameCapture.h"

#include <gtest/gtest.h>

using namespace BrightBox3D;

TEST(FrameCaptureTests, LastFrameIsReportedOnce)
{
    Editor::EditorOptions options;
    options.frames = 2;
    Editor::FrameCapture capture;
    capture.Configure(options);
    EXPECT_TRUE(capture.HasFrameLimit());
    EXPECT_FALSE(capture.CountFrame());
    capture.RestartCount();
    EXPECT_FALSE(capture.CountFrame());
    EXPECT_TRUE(capture.CountFrame());
    EXPECT_FALSE(capture.CountFrame());
}

TEST(FrameCaptureTests, NothingIsReportedWithoutALimit)
{
    Editor::FrameCapture capture;
    capture.Configure({});
    EXPECT_FALSE(capture.HasFrameLimit());
    EXPECT_FALSE(capture.CountFrame());
}
