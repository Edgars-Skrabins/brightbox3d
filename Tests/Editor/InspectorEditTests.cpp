#include "Panels/Inspector/InspectorEdit.h"

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

using namespace DeimosForge;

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

TEST(InspectorEditTests, AnotherActiveItemEndsTheEdit)
{
    ImGuiContext* context = ImGui::CreateContext();
    Editor::InspectorEdit edit;
    EXPECT_TRUE(edit.NeedsSnapshot(Core::Guid::Generate(), 1));
    context->ActiveId = 1;
    EXPECT_FALSE(edit.Finishes(false));
    EXPECT_FALSE(edit.Finishes(true));
    context->ActiveId = 2;
    EXPECT_TRUE(edit.Finishes(false));
    EXPECT_FALSE(edit.Finishes(false));
    context->ActiveId = 0;
    ImGui::DestroyContext(context);
}

TEST(InspectorEditTests, AnEditLeftForAnotherTargetIsHandedBackOnce)
{
    ImGuiContext* context = ImGui::CreateContext();
    Core::Guid first = Core::Guid::Generate();
    Editor::InspectorEdit edit;
    EXPECT_TRUE(edit.NeedsSnapshot(first, 1));
    edit.GetBefore().SetInt(7);
    EXPECT_EQ(edit.TakeUnfinished(), std::nullopt);
    context->ActiveId = 1;
    EXPECT_FALSE(edit.Finishes(true));
    EXPECT_EQ(edit.TakeUnfinished(), first);
    EXPECT_EQ(edit.GetBefore().GetInt(), 7);
    EXPECT_EQ(edit.TakeUnfinished(), std::nullopt);

    EXPECT_TRUE(edit.NeedsSnapshot(Core::Guid::Generate(), 1));
    context->ActiveId = 0;
    EXPECT_FALSE(edit.Finishes(false));
    ImGui::DestroyContext(context);
}
