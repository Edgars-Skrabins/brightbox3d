#include "Platform/KeyNames.h"

#include <gtest/gtest.h>

using namespace DeimosForge::Platform;

TEST(KeyNamesTests, EveryNameLeadsBackToItsButton)
{
    constexpr int NamedKeyCount = 105;
    int namedKeys = 0;
    for (int index = 0; index < KeyCount; ++index)
    {
        Key key = static_cast<Key>(index);
        if (!KeyName(key).empty())
        {
            EXPECT_EQ(FindKey(KeyName(key)), key) << KeyName(key);
            ++namedKeys;
        }
    }
    EXPECT_EQ(namedKeys, NamedKeyCount);
    for (MouseButton button : { MouseButton::Left, MouseButton::Right, MouseButton::Middle, MouseButton::Button4, MouseButton::Button5 })
    {
        EXPECT_EQ(FindMouseButton(MouseButtonName(button)), button);
    }
    for (int index = 0; index < GamepadButtonCount; ++index)
    {
        GamepadButton button = static_cast<GamepadButton>(index);
        EXPECT_EQ(FindGamepadButton(GamepadButtonName(button)), button);
    }
    for (int index = 0; index < GamepadAxisCount; ++index)
    {
        GamepadAxis axis = static_cast<GamepadAxis>(index);
        EXPECT_EQ(FindGamepadAxis(GamepadAxisName(axis)), axis);
    }
    EXPECT_EQ(FindKey("D"), Key::D);
    EXPECT_FALSE(FindKey("d"));
    EXPECT_FALSE(FindKey(""));
    EXPECT_FALSE(FindMouseButton(""));
}
