#include "PanelHost.h"

#include "PanelLayoutFile.h"
#include "Panels/AssetsPanel.h"
#include "Panels/InspectorPanel.h"
#include "Panels/LevelContentsPanel.h"
#include "Panels/LevelViewPanel.h"
#include "Panels/Profiler/ProfilerPanel.h"
#include "Panels/TerminalPanel.h"
#include "Panels/TilePalettePanel.h"
#include "Serialization/Json.h"

#include <imgui_internal.h>

#include <optional>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr EditorWindow DefaultPanels[] = { EditorWindow::LevelView, EditorWindow::LevelContents, EditorWindow::Inspector, EditorWindow::Assets, EditorWindow::Terminal };
    }

    PanelHost::PanelHost(EditorApplication& application) : m_application(application)
    {
    }

    PanelHost::~PanelHost() = default;

    void PanelHost::Load(const std::filesystem::path& path)
    {
        Serialization::JsonDocument document;
        std::optional<std::vector<PanelLayoutFile::PanelEntry>> entries;
        if (Serialization::LoadJsonFile(path, document))
        {
            entries = PanelLayoutFile::Read(document);
        }
        if (!entries)
        {
            OpenMissingDefaults();
            return;
        }
        for (const PanelLayoutFile::PanelEntry& entry : *entries)
        {
            EditorPanel& panel = CreateInstance(entry.type, entry.index);
            if (entry.state)
            {
                panel.LoadState(*entry.state);
            }
        }
    }

    void PanelHost::Save(const std::filesystem::path& path) const
    {
        Serialization::JsonDocument document;
        PanelLayoutFile::Write(m_panels, document);
        Serialization::SaveJsonFile(path, document);
    }

    EditorPanel& PanelHost::Create(EditorWindow type)
    {
        return CreateInstance(type, NextInstanceIndex(type));
    }

    EditorPanel& PanelHost::AddToDock(EditorWindow type, ImGuiID node)
    {
        EditorPanel& panel = Create(type);
        ImGui::DockBuilderDockWindow(panel.GetWindowName().c_str(), node);
        panel.RequestFocus();
        return panel;
    }

    void PanelHost::SetActive(const EditorPanel& panel)
    {
        m_active[static_cast<size_t>(panel.GetWindowType())] = panel.GetInstanceIndex();
    }

    void PanelHost::Reset()
    {
        for (const std::unique_ptr<EditorPanel>& panel : m_panels)
        {
            if (panel->GetInstanceIndex() > 1)
            {
                panel->Close();
            }
        }
        OpenMissingDefaults();
    }

    void PanelHost::RemoveClosed()
    {
        std::erase_if(m_panels, [](const std::unique_ptr<EditorPanel>& panel) { return !panel->IsOpen(); });
    }

    void PanelHost::Draw()
    {
        for (size_t index = 0; index < m_panels.size(); ++index)
        {
            m_panels[index]->Draw();
        }
    }

    void PanelHost::ApplyProjectKind(Runtime::ProjectKind kind)
    {
        for (const std::unique_ptr<EditorPanel>& panel : m_panels)
        {
            if (panel->GetWindowType() == EditorWindow::LevelView)
            {
                static_cast<LevelViewPanel&>(*panel).Set2D(kind == Runtime::ProjectKind::Game2D);
            }
        }
    }

    AssetsPanel* PanelHost::FindAssets() const
    {
        for (const std::unique_ptr<EditorPanel>& panel : m_panels)
        {
            if (panel->GetWindowType() == EditorWindow::Assets && panel->IsOpen() && static_cast<AssetsPanel&>(*panel).GetState().menuTarget)
            {
                return static_cast<AssetsPanel*>(panel.get());
            }
        }
        return FindActive<AssetsPanel>(EditorWindow::Assets);
    }

    EditorPanel* PanelHost::FindOpen(EditorWindow type) const
    {
        for (const std::unique_ptr<EditorPanel>& panel : m_panels)
        {
            if (panel->GetWindowType() == type && panel->IsOpen())
            {
                return panel.get();
            }
        }
        return nullptr;
    }

    EditorPanel* PanelHost::FindOpenActive(EditorWindow type) const
    {
        EditorPanel* active = FindInstance(type, m_active[static_cast<size_t>(type)]);
        return active ? active : FindOpen(type);
    }

    EditorPanel* PanelHost::FindInstance(EditorWindow type, int index) const
    {
        for (const std::unique_ptr<EditorPanel>& panel : m_panels)
        {
            if (panel->GetWindowType() == type && panel->IsOpen() && panel->GetInstanceIndex() == index)
            {
                return panel.get();
            }
        }
        return nullptr;
    }

    EditorPanel& PanelHost::CreateInstance(EditorWindow type, int index)
    {
        m_panels.push_back(MakePanel(type, index));
        return *m_panels.back();
    }

    std::unique_ptr<EditorPanel> PanelHost::MakePanel(EditorWindow type, int index) const
    {
        switch (type)
        {
        case EditorWindow::LevelView:
            return std::make_unique<LevelViewPanel>(m_application, index);
        case EditorWindow::LevelContents:
            return std::make_unique<LevelContentsPanel>(m_application, index);
        case EditorWindow::Inspector:
            return std::make_unique<InspectorPanel>(m_application, index);
        case EditorWindow::Assets:
            return std::make_unique<AssetsPanel>(m_application, index);
        case EditorWindow::TilePalette:
            return std::make_unique<TilePalettePanel>(m_application, index);
        case EditorWindow::Profiler:
            return std::make_unique<ProfilerPanel>(index);
        default:
            return std::make_unique<TerminalPanel>(m_application, index);
        }
    }

    int PanelHost::NextInstanceIndex(EditorWindow type) const
    {
        int index = 1;
        while (FindInstance(type, index))
        {
            ++index;
        }
        return index;
    }

    void PanelHost::OpenMissingDefaults()
    {
        for (EditorWindow type : DefaultPanels)
        {
            if (!FindOpen(type))
            {
                Create(type);
            }
        }
    }
}
