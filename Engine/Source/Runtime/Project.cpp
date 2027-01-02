#include "Runtime/Project.h"

#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/SharedLibrary.h"
#include "Core/StringUtils.h"
#include "Runtime/GameManifest.h"
#include "Runtime/PackageSchema.h"
#include "Runtime/ProjectTemplates.h"
#include "Serialization/ObjectSerializer.h"

#include <algorithm>

namespace DeimosForge::Runtime
{
    namespace
    {
        constexpr const char* SpritesPackage = "Sprites";
        constexpr const char* LegacySettingsKey = "settings";
        constexpr const char* LegacyGameModeKey = "gameMode";

        Project* s_current = nullptr;

        std::string SanitizeModuleName(const std::string& name)
        {
            std::string result;
            for (char c : name)
            {
                if (std::isalnum(static_cast<unsigned char>(c)))
                {
                    result += c;
                }
            }
            if (result.empty() || std::isdigit(static_cast<unsigned char>(result[0])))
            {
                result = GameManifest::DefaultName + result;
            }
            return result;
        }
    }

    std::filesystem::path Project::GetGameModulePath() const
    {
        return GetBinariesDirectory() / Core::SharedLibrary::PlatformFileName(m_settings.gameModule);
    }

    std::filesystem::path Project::GetStagingModulePath() const
    {
        return GetBinariesDirectory() / ProjectLayout::StagingFolder / Core::SharedLibrary::PlatformFileName(m_settings.gameModule);
    }

    std::vector<std::filesystem::path> Project::GetSourceDirectories() const
    {
        std::vector<std::filesystem::path> directories = { GetScriptsDirectory() };
        for (const ProjectPackage& package : m_packages.GetAll())
        {
            if (package.source == PackageSource::Engine)
            {
                continue;
            }
            std::filesystem::path folder = package.GetFolder(m_root);
            directories.push_back(folder / PackageSchema::SourceFolder);
            for (const std::string& feature : package.features)
            {
                directories.push_back(folder / PackageSchema::FeaturesFolder / feature / PackageSchema::SourceFolder);
            }
        }
        return directories;
    }

    Project* Project::GetCurrent()
    {
        return s_current;
    }

    void Project::SetCurrent(Project* project)
    {
        s_current = project;
    }

    bool Project::IsProjectDirectory(const std::filesystem::path& directory)
    {
        return std::filesystem::exists(directory / FileName);
    }

    bool Project::WriteSettings(const std::filesystem::path& path, const ProjectSettings& settings)
    {
        Serialization::JsonDocument document;
        document.SetObject();
        Serialization::SerializeProperties(settings, document, document.GetAllocator());
        return Serialization::SaveJsonFile(path, document);
    }

    Core::Result<void> Project::Create(const std::filesystem::path& directory, const std::string& name, ProjectKind kind)
    {
        if (std::filesystem::exists(directory / FileName))
        {
            return Core::Error(Core::EngineText::ProjectExists);
        }
        if (!Core::FileSystem::EnsureDirectory(directory / ProjectLayout::AssetsFolder) || !Core::FileSystem::EnsureDirectory(directory / ProjectLayout::ScriptsFolder))
        {
            return Core::Error(Core::EngineText::ProjectFoldersFailed);
        }
        ProjectSettings settings;
        settings.name = name;
        settings.engineVersion = Core::EngineVersion;
        settings.kind = kind;
        settings.gameModule = SanitizeModuleName(name);
        if (!WriteSettings(directory / FileName, settings))
        {
            return Core::Error(Core::EngineText::ProjectWriteFailed);
        }
        ProjectPackages packages;
        if (kind == ProjectKind::Game2D)
        {
            packages.Set({ .name = SpritesPackage });
        }
        if (Core::Result<void> saved = packages.Save(directory); !saved)
        {
            return saved;
        }
        if (std::optional<std::string> gitIgnore = ProjectTemplates::GitIgnore())
        {
            Core::FileSystem::WriteText(directory / ProjectLayout::GitIgnoreFileName, *gitIgnore);
        }
        return {};
    }

    Core::Result<void> Project::Open(const std::filesystem::path& directory)
    {
        Serialization::JsonDocument document;
        if (Core::Result<void> loaded = Serialization::LoadJsonFile(directory / FileName, document); !loaded)
        {
            return loaded;
        }
        if (!document.IsObject())
        {
            return Core::Error(Core::EngineText::ProjectInvalid);
        }
        Core::Result<ProjectPackages> packages = ProjectPackages::Load(directory);
        if (!packages)
        {
            return packages.GetError();
        }
        m_packages = std::move(*packages);
        std::error_code ec;
        m_root = std::filesystem::weakly_canonical(directory, ec);
        if (ec)
        {
            m_root = directory;
        }
        m_settings = ProjectSettings();
        Serialization::DeserializeProperties(m_settings, document);
        if (const Serialization::JsonValue* legacySettings = Serialization::FindMember(document, LegacySettingsKey))
        {
            Serialization::DeserializeProperties(m_settings, *legacySettings);
        }
        if (m_settings.name.empty())
        {
            m_settings.name = m_root.filename().string();
        }
        if (m_settings.gameModule.empty())
        {
            m_settings.gameModule = SanitizeModuleName(m_settings.name);
        }
        m_legacyGameMode.SetNull();
        if (const Serialization::JsonValue* gameMode = Serialization::FindMember(document, LegacyGameModeKey); gameMode && gameMode->IsObject())
        {
            m_legacyGameMode.CopyFrom(*gameMode, m_legacyGameMode.GetAllocator());
        }
        return {};
    }

    std::vector<SortingLayer> Project::GetSortingLayers() const
    {
        std::vector<SortingLayer> layers;
        for (size_t index = 0; index < std::min(m_settings.sortingLayerNames.size(), m_settings.sortingLayerIds.size()); ++index)
        {
            layers.push_back({ m_settings.sortingLayerIds[index], m_settings.sortingLayerNames[index] });
        }
        return layers;
    }

    void Project::SetSortingLayers(const std::vector<SortingLayer>& layers)
    {
        m_settings.sortingLayerNames.clear();
        m_settings.sortingLayerIds.clear();
        for (const SortingLayer& layer : layers)
        {
            m_settings.sortingLayerNames.push_back(layer.name);
            m_settings.sortingLayerIds.push_back(layer.id);
        }
        ApplyProfile();
    }

    void Project::ApplyProfile() const
    {
        ProjectProfile::Apply(m_settings.kind, m_settings.sortingLayerNames, m_settings.sortingLayerIds);
    }

    Framework::WindowSettings Project::GetWindowSettings() const
    {
        Framework::WindowSettings window{ .width = m_settings.windowWidth, .height = m_settings.windowHeight, .resizable = m_settings.windowResizable, .mode = m_settings.windowMode, .vSync = m_settings.vSync };
        window.LimitSize();
        return window;
    }

    void Project::SetWindowSettings(Framework::WindowSettings window)
    {
        window.LimitSize();
        m_settings.windowWidth = window.width;
        m_settings.windowHeight = window.height;
        m_settings.windowResizable = window.resizable;
        m_settings.windowMode = window.mode;
        m_settings.vSync = window.vSync;
    }

    bool Project::Save() const
    {
        return WriteSettings(m_root / FileName, m_settings);
    }

    bool Project::StampEngineVersion()
    {
        m_settings.engineVersion = Core::EngineVersion;
        return Save();
    }
}
