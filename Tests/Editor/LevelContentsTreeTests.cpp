#include "Commands/CommandRegistry.h"
#include "Common/TestUtilities.h"
#include "Editor/EditorTestTypes.h"
#include "EditorApplication.h"
#include "EditorCommands.h"
#include "Level/Level.h"
#include "Panels/LevelContents/LevelContentsTree.h"
#include "Runtime/Project.h"

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <filesystem>
#include <string>

using namespace DeimosForge;
using Level::LevelObject;

namespace
{
    class LevelContentsTreeTests : public ::testing::Test
    {
    protected:
        static constexpr const char* Filter = "crate";
        static constexpr int DeleteItemIndex = 2;

        void SetUp() override
        {
            std::filesystem::path root = Tests::MakeTempDirectory("LevelContentsTree");
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(root, "TreeTest")));
            ASSERT_TRUE(Tests::Succeeded(Context().GetProjectService().OpenProject(root)));
            Editor::RegisterEditorCommands(m_application);
            m_imgui = ImGui::CreateContext();
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.DisplaySize = ImVec2(800.0f, 600.0f);
            io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            io.ConfigInputTrickleEventQueue = false;
        }

        void TearDown() override
        {
            for (ImTextureData* texture : ImGui::GetPlatformIO().Textures)
            {
                texture->SetStatus(ImTextureStatus_Destroyed);
            }
            ImGui::DestroyContext(m_imgui);
            Editor::CommandRegistry::Get().Clear();
            Context().GetProjectService().CloseProject();
        }

        Editor::EditorContext& Context() { return m_application.GetContext(); }

        LevelObject* CreateCrate(LevelObject* parent)
        {
            return Context().GetObjectEditService().CreateObject(Tests::UnreadableOnceDeleted::StaticType(), "Crate", parent);
        }

        void DrawFrame()
        {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
            ImGui::SetNextWindowSize(ImVec2(500.0f, 500.0f));
            ImGui::Begin("Tree", nullptr, ImGuiWindowFlags_NoTitleBar);
            m_rowsTop = ImGui::GetCursorScreenPos().y;
            m_tree.DrawCollections(*Context().GetLevelService().GetEditLevel(), Filter);
            ImGui::End();
            ImGui::EndFrame();
        }

        void Click(const ImVec2& position, ImGuiMouseButton button)
        {
            ImGui::GetIO().AddMousePosEvent(position.x, position.y);
            DrawFrame();
            ImGui::GetIO().AddMouseButtonEvent(button, true);
            DrawFrame();
            ImGui::GetIO().AddMouseButtonEvent(button, false);
            DrawFrame();
            DrawFrame();
        }

        void DeleteFromMenuOfRow(int row)
        {
            const ImGuiStyle& style = ImGui::GetStyle();
            DrawFrame();
            float rowHeight = ImGui::GetFrameHeight() + style.ItemSpacing.y;
            Click(ImVec2(200.0f, m_rowsTop + (static_cast<float>(row) + 0.4f) * rowHeight), ImGuiMouseButton_Right);
            ASSERT_EQ(m_imgui->OpenPopupStack.Size, 1);
            ImVec2 menu = m_imgui->OpenPopupStack[0].Window->Pos;
            float itemHeight = ImGui::GetTextLineHeight() + style.ItemSpacing.y;
            Click(ImVec2(menu.x + style.WindowPadding.x * 2.0f, menu.y + style.WindowPadding.y + (static_cast<float>(DeleteItemIndex) + 0.4f) * itemHeight), ImGuiMouseButton_Left);
        }

        Editor::EditorApplication m_application{ Editor::EditorOptions() };
        Editor::LevelContentsTree m_tree{ m_application };
        ImGuiContext* m_imgui = nullptr;
        float m_rowsTop = 0.0f;
    };
}

TEST_F(LevelContentsTreeTests, AnOpenObjectCanBeDeletedFromItsMenu)
{
    Level::Level* level = Context().GetLevelService().GetEditLevel();
    size_t count = level->GetObjectCount();
    LevelObject* parent = CreateCrate(nullptr);
    CreateCrate(parent);
    Context().GetSelectionService().ClearSelection();
    DeleteFromMenuOfRow(1);
    EXPECT_EQ(level->GetObjectCount(), count);
}

TEST_F(LevelContentsTreeTests, SeveralObjectsCanBeDeletedFromTheMenuOfTheFirst)
{
    Level::Level* level = Context().GetLevelService().GetEditLevel();
    size_t count = level->GetObjectCount();
    Core::Guid first = CreateCrate(nullptr)->GetId();
    Core::Guid second = CreateCrate(nullptr)->GetId();
    Context().GetSelectionService().Select(first);
    Context().GetSelectionService().Select(second, Editor::SelectionMode::Toggle);
    DeleteFromMenuOfRow(1);
    EXPECT_EQ(level->GetObjectCount(), count);
}
