#include "Panels/Inspector/LevelInspector.h"

#include "Assets/AssetDatabase.h"
#include "EditorContext.h"
#include "EditorPreferences.h"
#include "EditorText.h"
#include "Level/Level.h"
#include "PropertyDrawer.h"
#include "Reflection/TypeRegistry.h"
#include "Serialization/ObjectSerializer.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace BrightBox3D::Editor
{
    namespace
    {
        using Framework::LevelGameplaySettings;

        constexpr Framework::GameplaySlot GameplaySlots[] = { Framework::GameplaySlot::GameMode, Framework::GameplaySlot::LevelBehavior };

        bool DrawClassCombo(const Reflection::TypeInfo& base, Framework::GameplaySlot slot, std::string& className, FieldAccess access)
        {
            bool changed = false;
            PropertyDrawer::BeginRow(Text(EditorText::ClassRowLabel, base.GetName()).c_str(), RowLabel::Normal);
            ImGui::BeginDisabled(access == FieldAccess::ReadOnly);
            if (ImGui::BeginCombo("##class", className.empty() ? Text(EditorText::None) : className.c_str()))
            {
                if (LevelGameplaySettings::IsOptional(slot) && ImGui::Selectable(Text(EditorText::None), className.empty()))
                {
                    className.clear();
                    changed = true;
                }
                for (const Reflection::TypeInfo* type : Reflection::TypeRegistry::GetDerived(base))
                {
                    if (ImGui::Selectable(type->GetName().c_str(), type->GetName() == className))
                    {
                        className = type->GetName();
                        changed = true;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            PropertyDrawer::EndRow();
            return changed;
        }
    }

    void LevelInspector::DrawCollectionList(Level::Level& level)
    {
        ImGui::SeparatorText(Text(EditorText::LevelCollections, Assets::AssetTypeName(Assets::AssetType::LevelCollection)).c_str());
        for (const auto& collection : level.GetCollections())
        {
            ImGui::BulletText("%s", collection->GetName().c_str());
        }
        if (m_context.GetLevelService().IsPlaying())
        {
            return;
        }
        if (ImGui::Button(Text(EditorText::NewCollection)))
        {
            m_context.GetSelectionService().SelectCollection(m_context.GetCollectionEditService().Create());
        }
        ImGui::SameLine();
        if (ImGui::BeginCombo("##addexisting", Text(EditorText::AddExistingCollection), ImGuiComboFlags_NoArrowButton))
        {
            for (const Assets::AssetRecord& record : Assets::AssetDatabase::Get().GetRecords(Assets::AssetType::LevelCollection))
            {
                if (level.FindCollection(record.guid))
                {
                    continue;
                }
                if (ImGui::Selectable(record.path.c_str()))
                {
                    m_context.GetCollectionEditService().AddExisting(record.guid);
                }
            }
            ImGui::EndCombo();
        }
    }

    bool LevelInspector::DrawGameplaySettings(Serialization::JsonDocument& levelSettings, Framework::GameplaySlot slot, FieldAccess access)
    {
        const Reflection::TypeInfo& base = LevelGameplaySettings::GetBaseType(slot);
        auto& allocator = levelSettings.GetAllocator();
        Serialization::JsonValue& entry = LevelGameplaySettings::GetOrCreateEntry(levelSettings, slot);
        std::string className = LevelGameplaySettings::GetClassName(entry);
        bool changed = DrawClassCombo(base, slot, className, access);
        if (changed)
        {
            LevelGameplaySettings::SetClassName(entry, className, allocator);
        }
        if (className.empty())
        {
            return changed;
        }
        const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(className);
        if (!type || !type->IsA(base) || type->IsAbstract())
        {
            ImGui::TextColored(EditorColorVec4(EditorColor::Missing), "%s", Text(EditorText::ClassNotLoaded, base.GetName(), className).c_str());
            return changed;
        }
        Serialization::JsonValue& settings = LevelGameplaySettings::GetObjectSettings(entry, allocator);
        std::unique_ptr<Reflection::EngineObject> temporary(type->CreateInstance());
        if (!temporary)
        {
            ImGui::TextColored(EditorColorVec4(EditorColor::Error), "%s", Text(EditorText::ScriptStopped));
            return changed;
        }
        Serialization::DeserializeProperties(*temporary, settings);
        PropertyDrawOptions options;
        options.instanceContext = false;
        options.access = access;
        if (PropertyDrawer::DrawObject(*temporary, options))
        {
            Serialization::JsonValue updated;
            Serialization::SerializeProperties(*temporary, updated, allocator);
            settings = std::move(updated);
            changed = true;
        }
        return changed;
    }

    void LevelInspector::DrawLevel()
    {
        Level::Level* level = m_context.GetLevelService().GetEditLevel();
        if (!level || m_context.GetLevelObjectEditService().IsEditingLevelObject())
        {
            return;
        }
        ImGui::TextUnformatted(Text(EditorText::LevelName, level->GetName()).c_str());
        if (m_edit.NeedsSnapshot(level->GetAsset(), m_context.GetUndoService().GetUndo().GetRevision() + m_context.GetLevelService().GetLevelRevision()))
        {
            m_edit.GetBefore().CopyFrom(level->GetSettings(), m_edit.GetBefore().GetAllocator());
        }
        bool changed = false;
        for (Framework::GameplaySlot slot : GameplaySlots)
        {
            ImGui::PushID(static_cast<int>(slot));
            ImGui::SeparatorText(LevelGameplaySettings::GetBaseType(slot).GetName().c_str());
            changed |= DrawGameplaySettings(level->GetSettings(), slot, m_context.GetLevelService().IsPlaying() ? FieldAccess::ReadOnly : FieldAccess::Editable);
            ImGui::PopID();
        }
        if (changed)
        {
            m_context.GetLevelService().MarkDirty(level->GetDefaultCollection());
        }
        if (m_edit.Finishes(changed))
        {
            m_context.GetUndoService().RecordLevelSettingsChange(m_edit.GetBefore());
        }
        DrawCollectionList(*level);
    }

    void LevelInspector::FinishEdit()
    {
        std::optional<Core::Guid> target = m_edit.TakeUnfinished();
        Level::Level* level = m_context.GetLevelService().GetEditLevel();
        if (target && level && level->GetAsset() == *target)
        {
            m_context.GetUndoService().RecordLevelSettingsChange(m_edit.GetBefore());
        }
    }

    void LevelInspector::DrawCollection(Level::LevelCollection* collection)
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!collection || !level || !m_context.GetLevelService().GetCollectionIndex(collection))
        {
            ImGui::TextDisabled("%s", Text(EditorText::NothingSelected));
            return;
        }
        ImGui::TextUnformatted(Assets::AssetTypeName(Assets::AssetType::LevelCollection));
        std::string name = collection->GetName();
        PropertyDrawer::BeginRow(Text(EditorText::Name), RowLabel::Normal);
        if (ImGui::InputText("##name", &name, ImGuiInputTextFlags_EnterReturnsTrue))
        {
            m_context.GetCollectionEditService().Rename(*collection, name);
        }
        PropertyDrawer::EndRow();
        const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecord(collection->GetAsset());
        ImGui::TextDisabled("%s", Text(EditorText::AssetPath, record ? record->path : std::string(Text(EditorText::NotSavedYet))).c_str());
        ImGui::TextUnformatted(Text(EditorText::CollectionRootCount, collection->GetRoots().size()).c_str());
        if (m_context.GetLevelService().IsPlaying() || m_context.GetLevelObjectEditService().IsEditingLevelObject())
        {
            return;
        }
        ImGui::BeginDisabled(collection->IsUnreadable());
        if (ImGui::Button(Text(EditorText::SetActive)))
        {
            m_context.GetLevelService().SetActiveCollection(collection);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(level->GetCollections().size() <= 1);
        if (ImGui::Button(Text(EditorText::RemoveFromLevel)))
        {
            m_context.GetCollectionEditService().Remove(*collection);
        }
        ImGui::EndDisabled();
    }
}
