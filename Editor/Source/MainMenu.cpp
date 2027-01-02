#include "MainMenu.h"

#include "Commands/CommandWidgets.h"
#include "EditorText.h"

#include <imgui.h>

#include <span>

namespace DeimosForge::Editor::MainMenu
{
    namespace
    {
        const ToolbarItem FileMenu[] = { CommandId::NewLevel, CommandId::NewScript, CommandId::Save, CommandId::BuildGame, ToolbarSeparator, CommandId::ProjectSettings, CommandId::OpenOtherProject, ToolbarSeparator, CommandId::Exit };
        const ToolbarItem EditMenu[] = { CommandId::Undo, CommandId::Redo, ToolbarSeparator, CommandId::Duplicate, CommandId::Delete, ToolbarSeparator, CommandId::Preferences };
        const ToolbarItem GameMenu[] = { CommandId::Play, CommandId::Compile };
        const ToolbarItem WindowMenu[] = { CommandId::NewLevelView, CommandId::NewLevelContents, CommandId::NewInspector, CommandId::NewAssets, CommandId::NewTerminal, CommandId::NewTilePalette, CommandId::NewProfiler, ToolbarSeparator, CommandId::ResetLayout };

        void DrawMenu(EditorText title, std::span<const ToolbarItem> items)
        {
            if (!ImGui::BeginMenu(Text(title)))
            {
                return;
            }
            for (const ToolbarItem& item : items)
            {
                if (item.separator)
                {
                    ImGui::Separator();
                    continue;
                }
                CommandMenuItem(item.id);
            }
            ImGui::EndMenu();
        }
    }

    void Draw()
    {
        if (!ImGui::BeginMainMenuBar())
        {
            return;
        }
        DrawMenu(EditorText::MenuFile, FileMenu);
        DrawMenu(EditorText::MenuEdit, EditMenu);
        DrawMenu(EditorText::MenuGame, GameMenu);
        DrawMenu(EditorText::MenuWindow, WindowMenu);
        ImGui::EndMainMenuBar();
    }
}
