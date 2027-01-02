#include "Services/ProjectService.h"

#include "Assets/AssetDatabase.h"
#include "EditorContext.h"
#include "Level/LevelSerializer.h"
#include "Reflection/GameErrors.h"
#include "Runtime/ProjectUpgrade.h"

namespace DeimosForge::Editor
{
    Core::Result<void> ProjectService::OpenProject(const std::filesystem::path& directory)
    {
        if (Core::Result<void> compatible = Runtime::ProjectUpgrade::RequireCompatible(directory); !compatible)
        {
            return compatible;
        }
        CloseProject();
        if (Core::Result<void> opened = m_project.Open(directory); !opened)
        {
            return opened;
        }
        Runtime::Project::SetCurrent(&m_project);
        m_project.ApplyProfile();
        Assets::AssetDatabase::Get().Open(m_project.GetRoot());
        m_context.GetScriptLibrary().SetRoot(m_project.GetScriptsDirectory());
        m_context.GetRecoveryService().OnProjectOpened();
        Reflection::GameErrors::SetSourceRoot(m_project.GetScriptsDirectory());
        if (OnProjectOpened)
        {
            OnProjectOpened();
        }
        m_context.GetLevelService().OpenStartupLevel();
        return {};
    }

    void ProjectService::CloseProject()
    {
        m_context.GetRecoveryService().OnProjectClosing();
        m_context.GetLevelObjectEditService().Reset();
        m_context.GetLevelService().Reset();
        m_context.GetSelectionService().Reset();
        m_context.GetUndoService().Clear();
        Level::LevelObjectLibrary::Get().Clear();
        Assets::AssetDatabase::Get().Close();
        m_context.GetScriptLibrary().SetRoot({});
        Runtime::Project::SetCurrent(nullptr);
        m_project = Runtime::Project();
        m_project.ApplyProfile();
    }
}
