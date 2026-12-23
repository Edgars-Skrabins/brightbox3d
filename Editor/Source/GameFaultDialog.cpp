#include "GameFaultDialog.h"

#include "EditorContext.h"
#include "EditorText.h"
#include "Labels.h"
#include "Theme.h"

#include <imgui.h>

namespace BrightBox3D::Editor
{
    namespace
    {
        constexpr const char* PopupId = "GameFault";
    }

    void GameFaultDialog::Draw(EditorContext& context, const std::function<void()>& close)
    {
        std::string title = LabelWithId(EditorText::GameFaultTitle, PopupId);
        if (m_openRequested)
        {
            ImGui::OpenPopup(title.c_str());
            m_openRequested = false;
        }
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            return;
        }
        ImGui::TextUnformatted(Text(EditorText::GameFaultExplanation));
        ImVec2 size(ScaledMetric(EditorMetric::DialogButtonWidth), 0);
        if (ImGui::Button(Text(EditorText::SaveAndClose), size))
        {
            if (context.GetLevelService().SaveUnsavedChanges())
            {
                close();
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(Text(EditorText::KeepWorking), size))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
