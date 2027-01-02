#include "Editor/ProjectFixture.h"
#include "EditorText.h"
#include "Level/LevelObject.h"
#include "Panels/LevelView/GizmoEdit.h"

#include <gtest/gtest.h>
#include <imgui.h>
#include <ImGuizmo.h>

using namespace DeimosForge;
using Level::LevelObject;

namespace
{
    class GizmoEditTests : public Tests::ProjectFixture
    {
    protected:
        static constexpr float ViewSize = 400.0f;
        static constexpr ImVec2 Handle{ 230.0f, 200.0f };
        static constexpr ImVec2 Halfway{ 245.0f, 200.0f };
        static constexpr ImVec2 Dragged{ 260.0f, 200.0f };

        enum class ViewCount
        {
            One,
            Two
        };

        void SetUp() override
        {
            ProjectFixture::SetUp();
            m_imgui = ImGui::CreateContext();
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.DisplaySize = ImVec2(ViewSize * 2.0f, ViewSize);
            io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            io.ConfigInputTrickleEventQueue = false;
            m_object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Dragged");
            m_other = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Other");
            m_target = m_object;
        }

        void TearDown() override
        {
            for (ImTextureData* texture : ImGui::GetPlatformIO().Textures)
            {
                texture->SetStatus(ImTextureStatus_Destroyed);
            }
            ImGui::DestroyContext(m_imgui);
            ProjectFixture::TearDown();
        }

        void DrawView(Editor::GizmoEdit& edit, const char* name, float left)
        {
            Editor::EditorCamera camera;
            camera.SetPosition({ 0.0f, 0.0f, -8.0f });
            camera.SetAngles(0.0f, 0.0f);
            ImGui::SetNextWindowPos(ImVec2(left, 0.0f));
            ImGui::SetNextWindowSize(ImVec2(ViewSize, ViewSize));
            ImGui::Begin(name, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
            edit.Draw(m_context, m_target, { camera.GetViewMatrix(), camera.GetProjectionMatrix(1.0f), camera.GetMode(), { ImVec2(left, 0.0f), ImVec2(ViewSize, ViewSize) } }, m_settings);
            ImGui::End();
        }

        void DrawViews()
        {
            DrawView(m_edit, "View", 0.0f);
            if (m_viewCount == ViewCount::Two)
            {
                DrawView(m_secondEdit, "Second View", ViewSize);
            }
        }

        void DrawFrame()
        {
            ImGui::NewFrame();
            ImGuizmo::BeginFrame();
            DrawViews();
            ImGui::EndFrame();
        }

        void Drag()
        {
            ImGui::GetIO().AddMousePosEvent(Handle.x, Handle.y);
            DrawFrame();
            DrawFrame();
            ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            DrawFrame();
            for (const ImVec2& position : { Halfway, Dragged })
            {
                ImGui::GetIO().AddMousePosEvent(position.x, position.y);
                DrawFrame();
            }
        }

        void Release()
        {
            ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            DrawFrame();
            DrawFrame();
        }

        ImGuiContext* m_imgui = nullptr;
        LevelObject* m_object = nullptr;
        LevelObject* m_other = nullptr;
        LevelObject* m_target = nullptr;
        Editor::GizmoSettings m_settings;
        Editor::GizmoEdit m_edit;
        Editor::GizmoEdit m_secondEdit;
        ViewCount m_viewCount = ViewCount::One;
    };
}

TEST_F(GizmoEditTests, ADragKeepsItsOperationUntilTheMouseIsReleased)
{
    Drag();
    ASSERT_TRUE(m_edit.IsEditing(m_object));
    m_settings.operation = Editor::GizmoOperation::Rotate;
    DrawFrame();
    EXPECT_TRUE(m_edit.IsEditing(m_object));
    Release();
    EXPECT_FALSE(m_edit.IsActive());
    EXPECT_FALSE(ImGuizmo::IsUsingAny());
    EXPECT_GT(m_object->GetTransform().GetLocalPosition().x, 0.1f);
    m_context.GetUndoService().Undo();
    EXPECT_EQ(m_object->GetTransform().GetLocalPosition(), Math::Vector3());
}

TEST_F(GizmoEditTests, LosingTheDraggedObjectEndsTheDrag)
{
    Drag();
    ASSERT_TRUE(m_edit.IsEditing(m_object));
    m_target = nullptr;
    DrawFrame();
    EXPECT_FALSE(m_edit.IsActive());
    EXPECT_FALSE(ImGuizmo::IsUsingAny());
    m_target = m_other;
    DrawFrame();
    Release();
    EXPECT_EQ(m_other->GetTransform().GetLocalPosition(), Math::Vector3());
}

TEST_F(GizmoEditTests, OnlyTheViewWithTheDragMovesTheObject)
{
    Drag();
    float dragged = m_object->GetTransform().GetLocalPosition().x;
    ASSERT_GT(dragged, 0.1f);
    Release();
    m_context.GetUndoService().Undo();

    m_viewCount = ViewCount::Two;
    Drag();
    EXPECT_TRUE(m_edit.IsActive());
    EXPECT_FALSE(m_secondEdit.IsActive());
    EXPECT_NEAR(m_object->GetTransform().GetLocalPosition().x, dragged, 0.001f);
    Release();
    m_context.GetUndoService().Undo();
    EXPECT_EQ(m_object->GetTransform().GetLocalPosition(), Math::Vector3());
    EXPECT_NE(m_context.GetUndoService().GetUndo().GetUndoName(), Editor::Text(Editor::EditorText::UndoTransform));
}
