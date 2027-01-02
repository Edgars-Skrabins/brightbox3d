#pragma once

#include "Core/Guid.h"
#include "Framework/WindowSettings.h"
#include "Runtime/ProjectLayout.h"
#include "Runtime/ProjectPackages.h"
#include "Runtime/ProjectSettings.h"
#include "Serialization/Json.h"

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Runtime
{
    class Project
    {
    public:
        static constexpr const char* FileName = ProjectLayout::ProjectFileName;

        static Core::Result<void> Create(const std::filesystem::path& directory, const std::string& name, ProjectKind kind = ProjectKind::Game3D);
        static bool IsProjectDirectory(const std::filesystem::path& directory);

        Core::Result<void> Open(const std::filesystem::path& directory);
        bool Save() const;
        bool StampEngineVersion();
        bool IsOpen() const { return !m_root.empty(); }

        const std::filesystem::path& GetRoot() const { return m_root; }
        std::filesystem::path GetAssetsDirectory() const { return m_root / ProjectLayout::AssetsFolder; }
        std::filesystem::path GetScriptsDirectory() const { return m_root / ProjectLayout::ScriptsFolder; }
        std::filesystem::path GetCacheDirectory() const { return m_root / ProjectLayout::CacheFolder; }
        std::filesystem::path GetBinariesDirectory() const { return m_root / ProjectLayout::BinariesFolder; }
        std::filesystem::path GetGameModulePath() const;
        std::filesystem::path GetStagingModulePath() const;
        std::filesystem::path GetBuildDirectory() const { return m_root / ProjectLayout::BuildFolder; }
        std::filesystem::path GetCompileDirectory() const { return GetCacheDirectory() / ProjectLayout::CompileCacheFolder; }
        std::filesystem::path GetHotReloadCacheDirectory() const { return GetCacheDirectory() / ProjectLayout::HotReloadCacheFolder; }
        std::filesystem::path GetRecoveryDirectory() const { return GetCacheDirectory() / ProjectLayout::RecoveryFolder; }
        std::vector<std::filesystem::path> GetSourceDirectories() const;
        const ProjectPackages& GetPackages() const { return m_packages; }
        const std::string& GetName() const { return m_settings.name; }

        const Core::Guid& GetStartupLevel() const { return m_settings.startupLevel; }
        void SetStartupLevel(const Core::Guid& level) { m_settings.startupLevel = level; }
        const Serialization::JsonValue* GetLegacyGameMode() const { return m_legacyGameMode.IsObject() ? &m_legacyGameMode : nullptr; }
        void ClearLegacyGameMode() { m_legacyGameMode.SetNull(); }
        float GetFixedTimeStep() const { return m_settings.fixedTimeStep; }
        void SetFixedTimeStep(float step) { m_settings.fixedTimeStep = step; }
        bool GetAutoHotReload() const { return m_settings.autoHotReload; }
        void SetAutoHotReload(bool enabled) { m_settings.autoHotReload = enabled; }
        const std::string& GetGameModuleName() const { return m_settings.gameModule; }

        ProjectKind GetKind() const { return m_settings.kind; }
        bool Is2D() const { return m_settings.kind == ProjectKind::Game2D; }
        std::vector<SortingLayer> GetSortingLayers() const;
        void SetSortingLayers(const std::vector<SortingLayer>& layers);
        void ApplyProfile() const;
        Framework::WindowSettings GetWindowSettings() const;
        void SetWindowSettings(Framework::WindowSettings window);

        static Project* GetCurrent();
        static void SetCurrent(Project* project);

    private:
        static bool WriteSettings(const std::filesystem::path& path, const ProjectSettings& settings);

        std::filesystem::path m_root;
        ProjectSettings m_settings;
        ProjectPackages m_packages;
        Serialization::JsonDocument m_legacyGameMode;
    };
}
