#include "LevelConflictDialog.h"

#include "Assets/AssetDatabase.h"
#include "Core/Log.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Labels.h"
#include "Theme.h"

#include <imgui.h>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr const char* PopupId = "LevelConflict";
    }

    void LevelConflictDialog::Update(EditorContext& context, LevelConflictResponse response)
    {
        LevelService& levels = context.GetLevelService();
        uint64_t revision = Assets::AssetDatabase::Get().GetRevision();
        if (revision == m_checkedRevision || levels.IsPlaying() || context.GetLevelObjectEditService().IsEditingLevelObject())
        {
            return;
        }
        m_checkedRevision = revision;
        m_isAsking = false;
        if (!levels.IsChangedOnDisk())
        {
            return;
        }
        if (!levels.HasUnsavedChanges())
        {
            levels.ReloadLevel();
        }
        else if (response == LevelConflictResponse::Ask)
        {
            m_isAsking = true;
        }
        else
        {
            Core::Log::Error(Text(EditorText::LevelChangedOnDisk, levels.GetEditLevel()->GetName()));
        }
    }

    void LevelConflictDialog::Choose(EditorContext& context, LevelVersion version)
    {
        m_isAsking = false;
        if (version == LevelVersion::Disk)
        {
            context.GetLevelService().ReloadLevel();
        }
        else
        {
            context.GetLevelService().KeepEditedLevel();
        }
    }

    void LevelConflictDialog::Draw(EditorContext& context)
    {
        std::string title = LabelWithId(EditorText::LevelConflictTitle, PopupId);
        if (m_isAsking && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
        {
            ImGui::OpenPopup(title.c_str());
        }
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            return;
        }
        ImGui::TextUnformatted(Text(EditorText::LevelConflictQuestion));
        ImVec2 size(ScaledMetric(EditorMetric::DialogButtonWidth), 0);
        if (ImGui::Button(Text(EditorText::LoadFromDisk), size))
        {
            Choose(context, LevelVersion::Disk);
        }
        ImGui::SameLine();
        if (ImGui::Button(Text(EditorText::KeepMine), size))
        {
            Choose(context, LevelVersion::Editor);
        }
        if (!m_isAsking)
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
