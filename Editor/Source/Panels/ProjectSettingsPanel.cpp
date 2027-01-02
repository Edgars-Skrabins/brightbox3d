#include "Panels/ProjectSettingsPanel.h"

#include "EditorApplication.h"
#include "EditorText.h"
#include "EditorWindows.h"
#include "Panels/InspectorPanel.h"
#include "PropertyDrawer.h"
#include "Reflection/ActiveModules.h"
#include "Sprites/SortingLayers.h"
#include "Sprites/SpriteRenderer.h"
#include "Theme.h"
#include "Widgets/PackageHint.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <optional>
#include <vector>

namespace DeimosForge::Editor
{
    ProjectSettingsPanel::ProjectSettingsPanel(EditorApplication& application) : m_application(application)
    {
    }

    bool ProjectSettingsPanel::DrawWindow()
    {
        using Framework::WindowMode;
        using Framework::WindowSettings;
        Runtime::Project& project = m_application.GetContext().GetProjectService().GetProject();
        WindowSettings window = project.GetWindowSettings();
        bool startsFullscreen = window.mode == WindowMode::Fullscreen;
        bool changed = false;
        auto drawSize = [&](EditorText label, const char* id, int& value, int minimum, int maximum)
        {
            PropertyDrawer::BeginRow(Text(label), RowLabel::Normal);
            changed |= ImGui::DragInt(id, &value, 1.0f, minimum, maximum, "%d", ImGuiSliderFlags_AlwaysClamp);
            PropertyDrawer::EndRow();
        };
        auto drawOption = [&](EditorText label, const char* id, bool& value)
        {
            PropertyDrawer::BeginRow(Text(label), RowLabel::Normal);
            changed |= ImGui::Checkbox(id, &value);
            PropertyDrawer::EndRow();
        };
        drawSize(EditorText::WindowWidth, "##windowWidth", window.width, WindowSettings::MinWidth, WindowSettings::MaxWidth);
        drawSize(EditorText::WindowHeight, "##windowHeight", window.height, WindowSettings::MinHeight, WindowSettings::MaxHeight);
        drawOption(EditorText::WindowResizable, "##windowResizable", window.resizable);
        drawOption(EditorText::WindowStartsFullscreen, "##windowFullscreen", startsFullscreen);
        drawOption(EditorText::WindowVSync, "##windowVSync", window.vSync);
        if (changed)
        {
            window.mode = startsFullscreen ? WindowMode::Fullscreen : WindowMode::Windowed;
            project.SetWindowSettings(window);
        }
        return changed;
    }

    bool ProjectSettingsPanel::DrawSortingLayers()
    {
        Runtime::Project& project = m_application.GetContext().GetProjectService().GetProject();
        std::vector<Runtime::SortingLayer> layers = Sprites::SortingLayers::Get().GetLayers();
        ImGui::TextWrapped("%s", Text(EditorText::SortingLayersHint));
        bool changed = false;
        std::optional<size_t> removed;
        std::optional<size_t> raised;
        for (size_t index = 0; index < layers.size(); ++index)
        {
            ImGui::PushID(layers[index].id);
            ImGui::BeginDisabled(index == 0);
            if (IconButton(Icon::ArrowUp, EditorText::MoveLayerUp))
            {
                raised = index;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(layers[index].id == Sprites::SortingLayers::DefaultId);
            if (IconButton(Icon::Trash2, EditorText::RemoveLayer))
            {
                removed = index;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-FLT_MIN);
            changed |= ImGui::InputText("##name", &layers[index].name);
            ImGui::PopID();
        }
        if (raised)
        {
            std::swap(layers[*raised], layers[*raised - 1]);
            changed = true;
        }
        if (removed)
        {
            layers.erase(layers.begin() + static_cast<std::ptrdiff_t>(*removed));
            changed = true;
        }
        if (ImGui::Button(Text(EditorText::AddLayer)))
        {
            layers.push_back({ Sprites::SortingLayers::Get().GetUnusedId(), Text(EditorText::NewLayerName) });
            changed = true;
        }
        if (changed)
        {
            project.SetSortingLayers(layers);
        }
        return changed;
    }

    void ProjectSettingsPanel::Draw()
    {
        if (!m_open)
        {
            return;
        }
        ImGui::SetNextWindowSize(ImVec2(ScaledMetric(EditorMetric::ProjectSettingsWindowWidth), ScaledMetric(EditorMetric::ProjectSettingsWindowHeight)), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin(WindowTitle(EditorWindow::ProjectSettings).c_str(), &m_open))
        {
            ImGui::End();
            return;
        }
        Runtime::Project& project = m_application.GetContext().GetProjectService().GetProject();
        bool changed = false;
        ImGui::TextUnformatted(Text(EditorText::ProjectName, project.GetName()).c_str());
        ImGui::TextDisabled("%s", project.GetRoot().generic_string().c_str());
        ImGui::TextDisabled("%s", Text(EditorText::GameModuleName, project.GetGameModuleName()).c_str());

        ImGui::SeparatorText(Text(EditorText::SettingsStartup));
        Core::Guid startup = project.GetStartupLevel();
        PropertyDrawer::BeginRow(Text(EditorText::StartupLevel), RowLabel::Normal);
        if (PropertyDrawer::AssetField("##startup", Assets::AssetType::Level, startup, FieldAccess::Editable))
        {
            project.SetStartupLevel(startup);
            changed = true;
        }
        PropertyDrawer::EndRow();

        ImGui::SeparatorText(Text(EditorText::SettingsSimulation));
        float rate = 1.0f / project.GetFixedTimeStep();
        PropertyDrawer::BeginRow(Text(EditorText::FixedUpdateRate), RowLabel::Normal);
        if (ImGui::DragFloat("##rate", &rate, 1.0f, 10.0f, 240.0f, "%.0f"))
        {
            project.SetFixedTimeStep(1.0f / std::max(rate, 1.0f));
            if (Level::Level* level = m_application.GetContext().GetLevelService().GetEditLevel())
            {
                level->SetFixedDeltaTime(project.GetFixedTimeStep());
            }
            changed = true;
        }
        PropertyDrawer::EndRow();

        ImGui::SeparatorText(Text(EditorText::SettingsWindow));
        changed |= DrawWindow();

        ImGui::SeparatorText(Text(EditorText::SettingsHotReload));
        bool autoReload = project.GetAutoHotReload();
        PropertyDrawer::BeginRow(Text(EditorText::CompileOnSave), RowLabel::Normal);
        if (ImGui::Checkbox("##auto", &autoReload))
        {
            project.SetAutoHotReload(autoReload);
            changed = true;
        }
        PropertyDrawer::EndRow();

        ImGui::SeparatorText(Text(EditorText::SettingsPackages));
        m_packages.Draw(m_application);

        ImGui::SeparatorText(Text(EditorText::SortingLayers));
        if (!PackageHint::Draw(Reflection::ActiveModules::GetMissingPackage(Sprites::SpriteRenderer::StaticType().GetModuleName())))
        {
            changed |= DrawSortingLayers();
        }

        if (changed)
        {
            project.Save();
        }
        ImGui::End();
    }
}
