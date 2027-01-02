#pragma once

#include "EditorWindows.h"
#include "Panels/EditorPanel.h"
#include "Runtime/ProjectProfile.h"

#include <imgui.h>

#include <array>
#include <filesystem>
#include <memory>
#include <vector>

namespace DeimosForge::Editor
{
    class AssetsPanel;
    class EditorApplication;

    class PanelHost
    {
    public:
        explicit PanelHost(EditorApplication& application);
        ~PanelHost();

        PanelHost(const PanelHost&) = delete;
        PanelHost& operator=(const PanelHost&) = delete;

        void Load(const std::filesystem::path& path);
        void Save(const std::filesystem::path& path) const;
        EditorPanel& Create(EditorWindow type);
        EditorPanel& AddToDock(EditorWindow type, ImGuiID node);
        void SetActive(const EditorPanel& panel);
        void Reset();
        void RemoveClosed();
        void Draw();
        void ApplyProjectKind(Runtime::ProjectKind kind);
        AssetsPanel* FindAssets() const;
        const std::vector<std::unique_ptr<EditorPanel>>& GetPanels() const { return m_panels; }

        template <typename T = EditorPanel>
        T* Find(EditorWindow type) const
        {
            return static_cast<T*>(FindOpen(type));
        }

        template <typename T = EditorPanel>
        T* FindActive(EditorWindow type) const
        {
            return static_cast<T*>(FindOpenActive(type));
        }

    private:
        EditorPanel* FindOpen(EditorWindow type) const;
        EditorPanel* FindOpenActive(EditorWindow type) const;
        EditorPanel* FindInstance(EditorWindow type, int index) const;
        EditorPanel& CreateInstance(EditorWindow type, int index);
        std::unique_ptr<EditorPanel> MakePanel(EditorWindow type, int index) const;
        int NextInstanceIndex(EditorWindow type) const;
        void OpenMissingDefaults();

        EditorApplication& m_application;
        std::vector<std::unique_ptr<EditorPanel>> m_panels;
        std::array<int, static_cast<size_t>(EditorWindow::Count)> m_active{};
    };
}
