#include "MainToolbar.h"

#include "Commands/CommandWidgets.h"
#include "EditorLayout.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "HotReload.h"

#include <imgui.h>

namespace DeimosForge::Editor::MainToolbar
{
    namespace
    {
        constexpr float PlayButtonWidth = 84.0f;
        constexpr float CompileAreaWidth = 300.0f;

        const ToolbarItem PlayToolbar[] = { CommandId::Play, CommandId::Pause, CommandId::Step };

        EditorColor CompileStateColor(const HotReload& hotReload)
        {
            switch (hotReload.GetState())
            {
            case CompileState::Failed:
                return EditorColor::Error;
            case CompileState::Compiling:
                return EditorColor::Warning;
            default:
                return EditorColor::Success;
            }
        }
    }

    void Draw(const HotReload& hotReload)
    {
        ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - ToolbarWidth(PlayToolbar, PlayButtonWidth)) * 0.5f);
        DrawToolbar(PlayToolbar, PlayButtonWidth);
        ImGui::SameLine(ImGui::GetWindowWidth() - CompileAreaWidth);
        CommandButton(hotReload.IsCompiling() ? CommandId::CancelCompile : CommandId::Compile);
        ImGui::SameLine();
        if (hotReload.IsCompilerMissing())
        {
            ImGui::TextLinkOpenURL(Text(EditorText::CompilerNotFound), EditorLayout::CompilerDownloadUrl);
            return;
        }
        ImGui::TextColored(EditorColorVec4(CompileStateColor(hotReload)), "%s", hotReload.GetStatusText().c_str());
    }
}
