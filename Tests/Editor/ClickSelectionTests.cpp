#include "Widgets/ClickSelection.h"

#include <gtest/gtest.h>
#include <imgui.h>

using namespace BrightBox3D;

TEST(ClickSelectionTests, EveryMultiSelectModifierToggles)
{
    ImGuiContext* context = ImGui::CreateContext();
    EXPECT_EQ(Editor::ClickSelectionMode(), Editor::SelectionMode::Replace);
    for (bool ImGuiIO::* modifier : { &ImGuiIO::KeyShift, &ImGuiIO::KeyCtrl, &ImGuiIO::KeySuper })
    {
        ImGui::GetIO().*modifier = true;
        EXPECT_EQ(Editor::ClickSelectionMode(), Editor::SelectionMode::Toggle);
        ImGui::GetIO().*modifier = false;
    }
    ImGui::DestroyContext(context);
}
