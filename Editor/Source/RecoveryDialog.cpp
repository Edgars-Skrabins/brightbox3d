#include "RecoveryDialog.h"

#include "Core/Log.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Labels.h"
#include "Theme.h"

#include <imgui.h>

namespace BrightBox3D::Editor
{
    namespace
    {
        constexpr const char* PopupId = "Recovery";
    }

    void RecoveryDialog::Draw(EditorContext& context)
    {
        RecoveryService& recovery = context.GetRecoveryService();
        std::string title = LabelWithId(EditorText::RecoveryTitle, PopupId);
        if (recovery.IsPending() && !ImGui::IsPopupOpen(title.c_str()))
        {
            ImGui::OpenPopup(title.c_str());
        }
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            return;
        }
        ImGui::TextUnformatted(Text(EditorText::RecoveryQuestion));
        ImVec2 size(ScaledMetric(EditorMetric::DialogButtonWidth), 0);
        if (ImGui::Button(Text(EditorText::RecoveryRestore), size))
        {
            if (Core::Result<void, EditorError> restored = recovery.Restore(); !restored)
            {
                Core::Log::Error(restored.GetError().GetText());
            }
            else
            {
                Core::Log::Info(Text(EditorText::RecoveryRestored));
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(Text(EditorText::RecoveryDiscard), size))
        {
            recovery.Discard();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
