#include "Services/LevelService.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/Log.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Framework/Camera.h"
#include "Level/LevelSerializer.h"
#include "PlaySession.h"
#include "Rendering/BuiltinAssets.h"
#include "Runtime/ProjectLayout.h"

#include <algorithm>

namespace DeimosForge::Editor
{
    namespace
    {
        bool HasDirtyCollection(const Level::Level* level)
        {
            return level && std::any_of(level->GetCollections().begin(), level->GetCollections().end(), [](const auto& collection) { return collection->IsDirty(); });
        }

        void ReportProtectedCollections(const Level::Level& level)
        {
            for (const auto& collection : level.GetCollections())
            {
                if (collection->IsUnreadable() && !collection->GetRoots().empty())
                {
                    Core::Log::Error(Text(EditorText::CollectionProtected, collection->GetName()));
                }
            }
        }
    }

    Level::Level* LevelService::GetActiveLevel() const
    {
        if (m_playSession && m_playSession->IsActive() && m_playSession->GetLevel())
        {
            return m_playSession->GetLevel();
        }
        return m_level.get();
    }

    std::unique_ptr<Level::Level> LevelService::ExchangeEditLevel(std::unique_ptr<Level::Level> level)
    {
        std::swap(m_level, level);
        m_activeCollection = nullptr;
        ++m_levelRevision;
        return level;
    }

    bool LevelService::IsPlaying() const
    {
        return m_playSession && m_playSession->IsActive();
    }

    void LevelService::Reset()
    {
        m_level.reset();
        m_activeCollection = nullptr;
    }

    bool LevelService::OpenLevel(const Core::Guid& levelAsset)
    {
        Core::Result<std::unique_ptr<Level::Level>> level = Level::LevelSerializer::LoadLevel(levelAsset);
        if (!level)
        {
            Core::Log::Error(Text(EditorText::OpenLevelFailed, level.GetError().GetText()));
            return false;
        }
        AdoptLevel(std::move(*level));
        m_context.GetRecoveryService().OnSaved();
        Core::Log::Info(Text(EditorText::OpenedLevel, m_level->GetName()));
        return true;
    }

    void LevelService::AdoptLevel(std::unique_ptr<Level::Level> level)
    {
        m_context.GetLevelObjectEditService().CloseLevelObjectEditor(EditorChanges::Discard);
        level->SetFixedDeltaTime(m_context.GetProjectService().GetProject().GetFixedTimeStep());
        m_level = std::move(level);
        m_activeCollection = nullptr;
        m_context.GetSelectionService().Reset();
        m_context.GetUndoService().Clear();
        ++m_levelRevision;
    }

    void LevelService::OpenStartupLevel()
    {
        Runtime::Project& project = m_context.GetProjectService().GetProject();
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        m_isStartupLevelMissing = project.GetStartupLevel().IsValid() && !database.FindRecord(project.GetStartupLevel());
        if (project.GetStartupLevel().IsValid() && !m_isStartupLevelMissing)
        {
            OpenLevel(project.GetStartupLevel());
            return;
        }
        auto levels = database.GetRecords(Assets::AssetType::Level);
        if (!levels.empty())
        {
            OpenLevel(levels.front().guid);
            return;
        }
        NewLevel(Runtime::ProjectLayout::LevelAssetPath(Core::Text(Core::EngineText::MainLevelName)));
        project.SetStartupLevel(m_level ? m_level->GetAsset() : Core::Guid{});
        project.Save();
    }

    bool LevelService::NewLevel(const std::string& relativePath)
    {
        Core::Result<Core::Guid> guid = Level::LevelSerializer::CreateLevelAsset(relativePath);
        if (!guid)
        {
            Core::Log::Error(Text(EditorText::CreateLevelFailed, guid.GetError().GetText()));
            return false;
        }
        if (!OpenLevel(*guid))
        {
            return false;
        }
        AddStartingObjects();
        m_context.GetUndoService().Clear();
        m_context.GetSelectionService().ClearSelection();
        SaveLevel();
        return true;
    }

    void LevelService::AddStartingObjects()
    {
        ObjectEditService& objects = m_context.GetObjectEditService();
        if (m_context.GetProjectService().GetProject().Is2D())
        {
            if (auto* camera = Reflection::Cast<Framework::Camera>(objects.CreateObject(Framework::Camera::StaticType(), Framework::Camera::StaticType().GetName())))
            {
                camera->ConfigureFor2D();
                camera->GetTransform().SetLocalPosition({ 0.0f, 0.0f, Framework::Camera::Default2DDepth });
            }
            return;
        }
        if (Level::LevelObject* sun = objects.CreateLight(Rendering::LightType::Directional))
        {
            sun->SetName(Text(EditorText::DirectionalLight));
            sun->GetTransform().SetLocalEulerAngles({ 50.0f, -30.0f, 0.0f });
            sun->GetTransform().SetLocalPosition({ 0.0f, 5.0f, 0.0f });
        }
        objects.CreateModelObject(Rendering::BuiltinAssets::Plane(), Text(EditorText::GroundName), Math::Vector3::Zero());
    }

    bool LevelService::SaveLevel()
    {
        if (IsPlaying())
        {
            Core::Log::Warning(Text(EditorText::StopPlayModeBeforeSaving));
            return false;
        }
        LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
        if (editing.IsEditingLevelObject())
        {
            bool savedObject = editing.SaveLevelObjectEditor();
            if (!savedObject)
            {
                Core::Log::Error(Text(EditorText::SaveLevelObjectFailed, m_level->GetName()));
            }
            return savedObject;
        }
        if (!m_level)
        {
            return false;
        }
        if (IsChangedOnDisk())
        {
            Core::Log::Error(Text(EditorText::LevelChangedOnDisk, m_level->GetName()));
            Assets::AssetDatabase::Get().Refresh();
            return false;
        }
        bool saved = Level::LevelSerializer::SaveLevel(*m_level);
        if (saved)
        {
            m_context.GetRecoveryService().OnSaved();
            Core::Log::Info(Text(EditorText::SavedLevel, m_level->GetName()));
        }
        else
        {
            ReportProtectedCollections(*m_level);
            Core::Log::Error(Text(EditorText::SaveLevelFailed, m_level->GetName()));
        }
        return saved;
    }

    bool LevelService::IsChangedOnDisk() const
    {
        return m_level && Level::LevelSerializer::IsChangedOnDisk(*m_level);
    }

    void LevelService::ReloadLevel()
    {
        if (OpenLevel(m_level->GetAsset()))
        {
            Core::Log::Info(Text(EditorText::LevelReloaded, m_level->GetName()));
        }
    }

    void LevelService::KeepEditedLevel()
    {
        Level::LevelFileStamps& stamps = m_level->GetFileStamps();
        for (const auto& collection : m_level->GetCollections())
        {
            if (stamps.IsChanged(collection->GetAsset()))
            {
                collection->SetDirty(true);
                stamps.Remember(collection->GetAsset());
            }
        }
        stamps.Remember(m_level->GetAsset());
    }

    bool LevelService::IsDirty() const
    {
        const LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
        if (editing.IsEditingLevelObject())
        {
            return editing.IsDirty();
        }
        return HasDirtyCollection(m_level.get());
    }

    bool LevelService::HasUnsavedChanges() const
    {
        return IsDirty() || HasDirtyCollection(m_context.GetLevelObjectEditService().GetStashedLevel());
    }

    bool LevelService::SaveUnsavedChanges()
    {
        LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
        if (editing.IsEditingLevelObject())
        {
            if (editing.IsDirty() && !editing.SaveLevelObjectEditor())
            {
                Core::Log::Error(Text(EditorText::SaveLevelObjectFailed, m_level->GetName()));
                return false;
            }
            editing.CloseLevelObjectEditor(EditorChanges::Discard);
        }
        return !IsDirty() || SaveLevel();
    }

    void LevelService::MarkDirty(Level::LevelCollection* collection)
    {
        LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
        if (editing.IsEditingLevelObject())
        {
            editing.MarkDirty();
        }
        if (collection)
        {
            collection->SetDirty(true);
        }
    }

    void LevelService::MarkDirty(const Level::LevelObject& object)
    {
        if (object.GetLevel() == m_level.get())
        {
            MarkDirty(object.GetCollection());
        }
    }

    Level::LevelCollection* LevelService::GetActiveCollection() const
    {
        Level::Level* level = GetActiveLevel();
        if (!level)
        {
            return nullptr;
        }
        if (m_activeCollection && GetCollectionIndex(m_activeCollection) && !m_activeCollection->IsUnreadable())
        {
            return m_activeCollection;
        }
        return level->GetDefaultCollection();
    }

    std::optional<size_t> LevelService::GetCollectionIndex(const Level::LevelCollection* collection) const
    {
        Level::Level* level = GetActiveLevel();
        if (!level || !collection)
        {
            return std::nullopt;
        }
        const auto& collections = level->GetCollections();
        for (size_t i = 0; i < collections.size(); ++i)
        {
            if (collections[i].get() == collection)
            {
                return i;
            }
        }
        return std::nullopt;
    }

    Level::LevelCollection* LevelService::GetCollectionByIndex(std::optional<size_t> index) const
    {
        Level::Level* level = GetActiveLevel();
        if (!level || !index || *index >= level->GetCollections().size())
        {
            return level ? level->GetDefaultCollection() : nullptr;
        }
        return level->GetCollections()[*index].get();
    }
}
