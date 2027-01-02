#include "EditorDockSpace.h"

#include "Core/Log.h"
#include "DockLayout.h"
#include "DockTabButtons.h"
#include "EditorApplication.h"
#include "EditorPlaySession.h"
#include "EditorText.h"
#include "MainToolbar.h"
#include "PanelHost.h"
#include "Panels/Profiler/ProfilerPanel.h"
#include "StatusBar.h"
#include "Theme.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <optional>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr ImGuiWindowFlags FixedWindowFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    }

    EditorDockSpace::EditorDockSpace(EditorApplication& application, PanelHost& panels) : m_application(application), m_panels(panels)
    {
    }

    void EditorDockSpace::Draw()
    {
        float toolbarHeight = ImGui::GetFrameHeight() + ScaledMetric(EditorMetric::ToolbarExtraHeight);
        float statusHeight = ImGui::GetFrameHeight();
        DrawToolbar(toolbarHeight);
        DrawDockHost(toolbarHeight, statusHeight);
        AddRequestedPanel();
        DockTabButtons::Draw(m_application);
        DrawStatusBar(statusHeight);
    }

    void EditorDockSpace::DrawToolbar(float height)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, height));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ScaledMetric(EditorMetric::ToolbarPaddingX), ScaledMetric(EditorMetric::ToolbarPaddingY)));
        ImGui::Begin("##Toolbar", nullptr, FixedWindowFlags | ImGuiWindowFlags_NoScrollbar);
        MainToolbar::Draw(*m_application.GetHotReload());
        ImGui::End();
        ImGui::PopStyleVar();
    }

    void EditorDockSpace::DrawDockHost(float top, float bottom)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + top));
        ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, viewport->WorkSize.y - top - bottom));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("##DockHost", nullptr, FixedWindowFlags | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus);
        ImGui::PopStyleVar();
        ImGuiID dockspace = ImGui::GetID("MainDockSpace");
        if (m_resetRequested || !ImGui::DockBuilderGetNode(dockspace))
        {
            m_resetRequested = false;
            DockLayout::ApplyDefault(dockspace, ImGui::GetWindowSize());
        }
        ImGui::DockSpace(dockspace, ImVec2(0, 0), ImGuiDockNodeFlags_None);
        ImGui::End();
    }

    void EditorDockSpace::DrawStatusBar(float height)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - height));
        ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, height));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ScaledMetric(EditorMetric::StatusBarPaddingX), ScaledMetric(EditorMetric::StatusBarPaddingY)));
        ImGui::Begin("##Status", nullptr, FixedWindowFlags);
        StatusBar::Draw(m_application.GetDevice().GetName(), m_application.GetRenderer().GetStatistics(), m_application.GetContext().GetLevelService().GetActiveLevel(), m_application.GetPlaySession()->GetInterruption());
        ImGui::End();
        ImGui::PopStyleVar();
    }

    void EditorDockSpace::AddRequestedPanel()
    {
        if (m_requestedPanel.empty())
        {
            return;
        }
        std::optional<EditorWindow> type = FindWindowById(m_requestedPanel);
        if (!type)
        {
            Core::Log::Error(Text(EditorText::UnknownPanel, m_requestedPanel));
            m_requestedPanel.clear();
            return;
        }
        for (EditorWindow neighbor : { *type, EditorWindow::Terminal, EditorWindow::Inspector })
        {
            const EditorPanel* first = m_panels.Find(neighbor);
            const ImGuiWindow* window = first ? ImGui::FindWindowByName(first->GetWindowName().c_str()) : nullptr;
            if (window && window->DockId != 0)
            {
                EditorPanel& added = m_panels.AddToDock(*type, window->DockId);
                if (*type == EditorWindow::Profiler)
                {
                    static_cast<ProfilerPanel&>(added).StartRecording();
                }
                m_requestedPanel.clear();
                return;
            }
        }
    }
}
