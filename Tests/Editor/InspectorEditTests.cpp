#include "Panels/Inspector/InspectorEdit.h"

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

using namespace BrightBox3D;

TEST(InspectorEditTests, ADragIsOneEditThatStartsWhereItBegan)
{
    ImGuiContext* context = ImGui::CreateContext();
    Core::Guid target = Core::Guid::Generate();
    Editor::InspectorEdit edit;
    EXPECT_TRUE(edit.NeedsSnapshot(target, 1));
    EXPECT_FALSE(edit.NeedsSnapshot(target, 1));

    context->ActiveId = 1;
    EXPECT_FALSE(edit.Finishes(true));
    EXPECT_FALSE(edit.NeedsSnapshot(target, 2));
    EXPECT_FALSE(edit.Finishes(true));
    EXPECT_FALSE(edit.Finishes(false));
    context->ActiveId = 0;
    EXPECT_FALSE(edit.NeedsSnapshot(target, 2));
    EXPECT_TRUE(edit.Finishes(false));
    EXPECT_FALSE(edit.Finishes(false));
    EXPECT_TRUE(edit.NeedsSnapshot(target, 2));

    EXPECT_TRUE(edit.Finishes(true));
    ImGui::DestroyContext(context);
}
