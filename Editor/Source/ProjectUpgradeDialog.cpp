#include "ProjectUpgradeDialog.h"

#include "Core/EngineInfo.h"
#include "Core/Log.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "Labels.h"
#include "Theme.h"

#include <imgui.h>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr const char* PopupId = "ProjectUpgrade";
    }

    void ProjectUpgradeDialog::Open(const std::filesystem::path& project, const Runtime::ProjectVersionStatus& status)
    {
        m_project = project;
        m_status = status;
        m_error.clear();
        m_openRequested = true;
    }

    std::optional<std::filesystem::path> ProjectUpgradeDialog::Draw()
    {
        std::string title = LabelWithId(EditorText::UpgradeTitle, PopupId);
        if (m_openRequested)
        {
            ImGui::OpenPopup(title.c_str());
            m_openRequested = false;
        }
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            return std::nullopt;
        }
        std::optional<std::filesystem::path> toOpen;
        bool interrupted = m_status.compatibility == Runtime::ProjectCompatibility::Interrupted;
        ImGui::PushTextWrapPos(ScaledMetric(EditorMetric::DialogTextWidth));
        ImGui::TextUnformatted(m_project.generic_string().c_str());
        ImGui::Spacing();
        ImGui::TextUnformatted(interrupted ? Text(EditorText::UpgradeInterrupted, m_status.version).c_str() : Text(EditorText::UpgradeQuestion, m_status.version, Core::EngineVersion).c_str());
        ImGui::Spacing();
        ImGui::TextUnformatted(interrupted ? Text(EditorText::RestoreExplanation, m_status.backup.filename().string()).c_str() : Text(EditorText::UpgradeExplanation));
        if (!m_error.empty())
        {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, EditorColorVec4(EditorColor::Error));
            ImGui::TextUnformatted(m_error.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        ImVec2 size(ScaledMetric(EditorMetric::DialogButtonWidth), 0);
        if (ImGui::Button(Text(interrupted ? EditorText::RestoreBackup : EditorText::Upgrade), size) && Run())
        {
            toOpen = m_project;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(Text(EditorText::Cancel), size))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
        return toOpen;
    }

    bool ProjectUpgradeDialog::Run()
    {
        bool interrupted = m_status.compatibility == Runtime::ProjectCompatibility::Interrupted;
        Core::Result<std::filesystem::path> folder = interrupted ? Runtime::ProjectUpgrade::Restore(m_project) : Runtime::ProjectUpgrade::Upgrade(m_project);
        if (folder)
        {
            Core::Log::Info(Text(interrupted ? EditorText::BackupRestored : EditorText::ProjectUpgraded, folder->generic_string()));
            return true;
        }
        m_error = folder.GetError().GetText();
        Core::Log::Error(m_error);
        if (Core::Result<Runtime::ProjectVersionStatus> status = Runtime::ProjectUpgrade::Inspect(m_project))
        {
            m_status = *status;
        }
        return false;
    }
}
