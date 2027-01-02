#include "EditorCommandLine.h"
#include "FrameCapture.h"

#include <gtest/gtest.h>

using namespace DeimosForge;

TEST(FrameCaptureTests, LastFrameIsReportedOnce)
{
    Editor::EditorOptions options;
    options.frames = 2;
    Editor::FrameCapture capture;
    capture.Configure(options);
    EXPECT_FALSE(capture.CountFrame());
    EXPECT_TRUE(capture.CountFrame());
    EXPECT_FALSE(capture.CountFrame());
}

TEST(FrameCaptureTests, CompilingAndBuildingEndAfterOneFrame)
{
    for (bool Editor::EditorOptions::* action : { &Editor::EditorOptions::compile, &Editor::EditorOptions::build })
    {
        Editor::EditorOptions options;
        options.*action = true;
        Editor::FrameCapture capture;
        capture.Configure(options);
        EXPECT_TRUE(capture.CountFrame());
    }
}

TEST(FrameCaptureTests, NothingIsReportedWithoutALimit)
{
    Editor::FrameCapture capture;
    capture.Configure({});
    EXPECT_FALSE(capture.CountFrame());
}
