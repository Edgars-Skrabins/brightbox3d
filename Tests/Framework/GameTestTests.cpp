#include "Framework/GameTest.h"
#include "Platform/Input.h"
#include "Platform/Window.h"

#include <gtest/gtest.h>

using namespace DeimosForge;

namespace
{
    class OpenGameTest : public Framework::GameTest
    {
    public:
        using GameTest::Expect;
        using GameTest::Finish;
        using GameTest::MoveMouse;
        using GameTest::Press;
        using GameTest::Release;
    };
}

TEST(GameTestTests, AFailedExpectationRecordsMessageFileAndLine)
{
    OpenGameTest test;
    test.Expect(true, "holds");
    EXPECT_TRUE(test.GetFailures().empty());
    int line = 0;
    for (int frame = 0; frame < 3; ++frame)
    {
        line = __LINE__ + 1;
        test.Expect(false, "broken");
    }
    ASSERT_EQ(test.GetFailures().size(), 1u);
    EXPECT_EQ(test.GetFailures()[0].message, "broken");
    EXPECT_NE(test.GetFailures()[0].file.find("GameTestTests.cpp"), std::string::npos);
    EXPECT_EQ(test.GetFailures()[0].line, line);
}

TEST(GameTestTests, FinishEndsTheTest)
{
    OpenGameTest test;
    EXPECT_FALSE(test.IsFinished());
    test.Finish();
    EXPECT_TRUE(test.IsFinished());
}

TEST(GameTestTests, InputIsSeenOnTheNextFrame)
{
    Platform::WindowDesc desc;
    desc.visible = false;
    Platform::Window window(desc);
    ASSERT_TRUE(window.IsValid());
    Platform::Input::SetWindow(&window);
    OpenGameTest test;
    test.Press(Platform::Key::W);
    test.Press(Platform::MouseButton::Left);
    test.MoveMouse({ 30.0f, 40.0f });
    window.GetInput().BeginFrame();
    EXPECT_TRUE(window.GetInput().WasKeyPressed(Platform::Key::W));
    EXPECT_TRUE(window.GetInput().IsMouseButtonDown(Platform::MouseButton::Left));
    EXPECT_FLOAT_EQ(window.GetInput().GetMousePosition().x, 30.0f);
    test.Release(Platform::Key::W);
    test.Release(Platform::MouseButton::Left);
    window.GetInput().BeginFrame();
    EXPECT_FALSE(window.GetInput().IsKeyDown(Platform::Key::W));
    EXPECT_FALSE(window.GetInput().IsMouseButtonDown(Platform::MouseButton::Left));
    Platform::Input::SetWindow(nullptr);
}
