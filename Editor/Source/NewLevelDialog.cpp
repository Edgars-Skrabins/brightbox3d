#include "NewLevelDialog.h"

#include "EditorApplication.h"
#include "EditorText.h"
#include "Labels.h"
#include "Runtime/ProjectLayout.h"
#include "Theme.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr const char* PopupId = "NewLevel";
    }

    void NewLevelDialog::Open()
    {
        m_openRequested = true;
        m_name = Assets::NewAssetName(Assets::AssetType::Level);
    }

    void NewLevelDialog::Draw(EditorApplication& application)
    {
        std::string title = LabelWithId(EditorText::NewLevelTitle, PopupId);
        if (m_openRequested)
        {
            ImGui::OpenPopup(title.c_str());
            m_openRequested = false;
        }
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            return;
        }
        ImGui::InputText(Text(EditorText::Name), &m_name);
        if (ImGui::Button(Text(EditorText::Create), ImVec2(ScaledMetric(EditorMetric::DialogButtonWidth), 0)) && !m_name.empty())
        {
            application.RequestNewLevel(Runtime::ProjectLayout::LevelAssetPath(m_name));
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(Text(EditorText::Cancel), ImVec2(ScaledMetric(EditorMetric::DialogButtonWidth), 0)))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
