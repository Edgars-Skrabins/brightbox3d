#include "UnsavedChangesDialog.h"

#include "EditorContext.h"
#include "EditorText.h"
#include "Labels.h"
#include "PlaySession.h"
#include "Theme.h"

#include <imgui.h>

#include <utility>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr const char* PopupId = "UnsavedChanges";
    }

    void UnsavedChangesDialog::Request(std::function<void()> action, UnsavedChangesScope scope)
    {
        m_action = std::move(action);
        m_scope = scope;
        m_stage = Stage::Requested;
    }

    void UnsavedChangesDialog::Choose(UnsavedChangesChoice choice)
    {
        switch (choice)
        {
        case UnsavedChangesChoice::Save:
            m_stage = Stage::Saving;
            break;
        case UnsavedChangesChoice::Discard:
            m_stage = Stage::Discarding;
            break;
        case UnsavedChangesChoice::Cancel:
            m_stage = Stage::Idle;
            m_action = nullptr;
            break;
        }
    }

    void UnsavedChangesDialog::Run()
    {
        std::function<void()> action = std::exchange(m_action, nullptr);
        m_stage = Stage::Idle;
        action();
    }

    bool UnsavedChangesDialog::HasUnsavedChanges(const LevelService& levels) const
    {
        return m_scope == UnsavedChangesScope::EditedLevelObject ? levels.IsDirty() : levels.HasUnsavedChanges();
    }

    bool UnsavedChangesDialog::Save(LevelService& levels) const
    {
        return m_scope == UnsavedChangesScope::EditedLevelObject ? levels.SaveLevel() : levels.SaveUnsavedChanges();
    }

    std::string UnsavedChangesDialog::MakeQuestion(const LevelService& levels) const
    {
        return m_scope == UnsavedChangesScope::EditedLevelObject ? Text(EditorText::UnsavedLevelObjectQuestion, levels.GetEditLevel()->GetName()) : std::string(Text(EditorText::UnsavedChangesQuestion));
    }

    void UnsavedChangesDialog::Update(EditorContext& context)
    {
        LevelService& levels = context.GetLevelService();
        switch (m_stage)
        {
        case Stage::Requested:
            if (levels.IsPlaying())
            {
                levels.GetPlaySession()->Stop();
            }
            if (HasUnsavedChanges(levels))
            {
                m_question = MakeQuestion(levels);
                m_stage = Stage::Asking;
                m_openRequested = true;
            }
            else
            {
                Run();
            }
            break;
        case Stage::Saving:
            if (Save(levels))
            {
                Run();
            }
            else
            {
                Choose(UnsavedChangesChoice::Cancel);
            }
            break;
        case Stage::Discarding:
            Run();
            break;
        case Stage::Idle:
        case Stage::Asking:
            break;
        }
    }

    void UnsavedChangesDialog::Draw()
    {
        std::string title = LabelWithId(EditorText::UnsavedChangesTitle, PopupId);
        if (m_openRequested)
        {
            ImGui::OpenPopup(title.c_str());
            m_openRequested = false;
        }
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            return;
        }
        auto drawChoice = [this](EditorText label, UnsavedChangesChoice choice)
        {
            if (ImGui::Button(Text(label), ImVec2(ScaledMetric(EditorMetric::DialogButtonWidth), 0)))
            {
                Choose(choice);
                ImGui::CloseCurrentPopup();
            }
        };
        ImGui::TextUnformatted(m_question.c_str());
        drawChoice(EditorText::Save, UnsavedChangesChoice::Save);
        ImGui::SameLine();
        drawChoice(EditorText::DontSave, UnsavedChangesChoice::Discard);
        ImGui::SameLine();
        drawChoice(EditorText::Cancel, UnsavedChangesChoice::Cancel);
        ImGui::EndPopup();
    }
}
