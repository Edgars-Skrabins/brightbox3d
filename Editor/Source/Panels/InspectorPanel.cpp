#include "Panels/InspectorPanel.h"

#include "Assets/AssetDatabase.h"
#include "EditorApplication.h"
#include "EditorText.h"
#include "EditorWindows.h"
#include "Theme.h"

#include <imgui.h>

#include <algorithm>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr const char* LockedKey = "locked";

        void PushTargetId(const InspectorTarget& target)
        {
            switch (target.focus)
            {
            case SelectionFocus::Objects:
                ImGui::PushID(target.object.ToString().c_str());
                break;
            case SelectionFocus::Asset:
                ImGui::PushID(target.asset.ToString().c_str());
                break;
            case SelectionFocus::Collection:
                ImGui::PushID(target.collection);
                break;
            default:
                ImGui::PushID(static_cast<int>(target.focus));
                break;
            }
        }
    }

    InspectorPanel::InspectorPanel(EditorApplication& application, int instanceIndex) : EditorPanel(EditorWindow::Inspector, instanceIndex), m_application(application), m_object(application), m_asset(application), m_level(application.GetContext())
    {
    }

    InspectorPanel::~InspectorPanel() = default;

    void InspectorPanel::SetLocked(bool locked)
    {
        m_locked = locked ? std::optional<InspectorTarget>(SelectedTarget()) : std::nullopt;
    }

    void InspectorPanel::SaveState(Serialization::JsonValue& state, Serialization::JsonAllocator& allocator) const
    {
        Serialization::SetMember(state, LockedKey, Serialization::JsonValue(m_locked.has_value() || m_lockPending), allocator);
    }

    void InspectorPanel::LoadState(const Serialization::JsonValue& state)
    {
        m_lockPending = Serialization::GetBool(state, LockedKey);
    }

    InspectorTarget InspectorPanel::SelectedTarget() const
    {
        SelectionService& selection = m_application.GetContext().GetSelectionService();
        InspectorTarget target;
        target.focus = selection.GetFocus();
        if (Level::LevelObject* object = selection.GetPrimarySelection())
        {
            target.object = object->GetId();
        }
        target.asset = selection.GetSelectedAsset();
        target.collection = selection.GetSelectedCollection();
        return target;
    }

    bool InspectorPanel::TargetExists(const InspectorTarget& target) const
    {
        EditorContext& context = m_application.GetContext();
        switch (target.focus)
        {
        case SelectionFocus::Objects:
        {
            Level::Level* level = context.GetLevelService().GetActiveLevel();
            return level && level->FindObject(target.object);
        }
        case SelectionFocus::Asset:
            return Assets::AssetDatabase::Get().FindRecord(target.asset) != nullptr;
        case SelectionFocus::Collection:
            return context.GetLevelService().GetCollectionIndex(target.collection).has_value();
        case SelectionFocus::Level:
            return context.GetLevelService().GetEditLevel() != nullptr;
        default:
            return true;
        }
    }

    void InspectorPanel::DrawLockButton()
    {
        float x = ImGui::GetCursorScreenPos().x + std::max(0.0f, ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight());
        ImGui::SetCursorScreenPos(ImVec2(x, ImGui::GetCursorScreenPos().y));
        if (IconButton(m_locked ? Icon::Lock : Icon::LockOpen, EditorText::LockInspector))
        {
            SetLocked(!m_locked);
        }
    }

    void InspectorPanel::DrawObject(const Core::Guid& id)
    {
        EditorContext& context = m_application.GetContext();
        Level::Level* level = context.GetLevelService().GetActiveLevel();
        Level::LevelObject* object = level ? level->FindObject(id) : nullptr;
        if (!object)
        {
            return;
        }
        size_t selected = context.GetSelectionService().GetSelection().size();
        if (!m_locked && selected > 1)
        {
            ImGui::TextDisabled("%s", Text(EditorText::MultipleObjectsSelected, selected).c_str());
        }
        m_object.Draw(*object);
    }

    void InspectorPanel::DrawMissingTarget()
    {
        ImGui::TextDisabled("%s", Text(EditorText::LockedTargetMissing));
        if (ImGui::Button(Text(EditorText::Unlock)))
        {
            m_locked.reset();
        }
    }

    void InspectorPanel::DrawTarget(const InspectorTarget& target)
    {
        switch (target.focus)
        {
        case SelectionFocus::Objects:
            DrawObject(target.object);
            break;
        case SelectionFocus::Asset:
            m_asset.Draw(target.asset);
            break;
        case SelectionFocus::Collection:
            m_level.DrawCollection(target.collection);
            break;
        case SelectionFocus::Level:
            m_level.DrawLevel();
            break;
        default:
            ImGui::TextDisabled("%s", Text(EditorText::SelectObjectOrAsset));
            break;
        }
    }

    void InspectorPanel::FinishEdits()
    {
        m_object.FinishEdit();
        m_asset.FinishEdit();
        m_level.FinishEdit();
    }

    const InspectorTarget& InspectorPanel::ChooseTarget()
    {
        InspectorTarget target = m_locked ? *m_locked : SelectedTarget();
        bool isLeaving = target != m_drawn && !m_isLeavingTarget && TargetExists(m_drawn);
        if (target != m_drawn && !isLeaving)
        {
            FinishEdits();
            m_drawn = target;
        }
        m_isLeavingTarget = isLeaving;
        return m_drawn;
    }

    void InspectorPanel::Draw()
    {
        if (!BeginWindow())
        {
            FinishEdits();
            ImGui::End();
            return;
        }
        if (m_lockPending)
        {
            m_lockPending = false;
            SetLocked(true);
        }
        DrawLockButton();
        const InspectorTarget& target = ChooseTarget();
        if (m_locked && !TargetExists(target))
        {
            DrawMissingTarget();
        }
        else
        {
            PushTargetId(target);
            DrawTarget(target);
            ImGui::PopID();
        }
        ImGui::End();
    }
}
