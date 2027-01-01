#include "EditorGui.h"

#include "EditorPreferences.h"
#include "EditorWindows.h"
#include "ImGui/ImGuiPlatform.h"
#include "ImGui/ImGuiRenderer.h"
#include "Platform/Window.h"
#include "Theme.h"

#include <imgui.h>
#include <ImGuizmo.h>

namespace DeimosForge::Editor
{
    EditorGui::EditorGui(Platform::Window& window, RHI::Device& device, Rendering::ShaderLibrary& shaders, const std::filesystem::path& layoutPath) : m_layoutPath(layoutPath.string())
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigWindowsMoveFromTitleBarOnly = true;
        MigrateEditorLayout(m_layoutPath);
        io.IniFilename = m_layoutPath.c_str();
        ApplyTheme();
        LoadEditorFonts(window.GetContentScale().x);
        m_platform = std::make_unique<ImGuiPlatform>(window);
        m_renderer = std::make_unique<ImGuiRenderer>(device, shaders);
    }

    EditorGui::~EditorGui()
    {
        m_renderer.reset();
        m_platform.reset();
        ImGui::DestroyContext();
    }

    void EditorGui::BeginFrame(float deltaTime)
    {
        if (EditorPreferences::Get().GetRevision() != m_themeRevision)
        {
            ApplyTheme();
        }
        m_platform->NewFrame(deltaTime);
        ImGui::NewFrame();
        ImGuizmo::BeginFrame();
    }

    void EditorGui::EndFrame()
    {
        ImGui::Render();
    }

    void EditorGui::Render(RHI::CommandList& commands, RHI::Texture* target)
    {
        m_renderer->Render(commands, ImGui::GetDrawData(), target);
    }

    void EditorGui::ApplyTheme()
    {
        m_themeRevision = EditorPreferences::Get().GetRevision();
        ApplyEditorTheme(1.0f);
    }
}
