#include "PlaySession.h"

#include "Core/Log.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Level/LevelSerializer.h"
#include "Runtime/RenderContext.h"
#include "Runtime/SaveDirectory.h"
#include "UI/ScreenRenderer.h"

#include <algorithm>

namespace DeimosForge::Editor
{
    PlaySession::PlaySession(EditorContext& context, Runtime::RenderContext* renderContext) : m_context(context), m_renderContext(renderContext)
    {
    }

    PlaySession::~PlaySession()
    {
        if (IsActive())
        {
            Stop();
        }
    }

    std::unique_ptr<Framework::GameHost> PlaySession::CreateHost()
    {
        const Runtime::Project& project = m_context.GetProjectService().GetProject();
        Framework::GameHostSettings settings;
        settings.saveDirectory = IsAutomated() ? Runtime::SaveDirectory::ResetForAutomatedRun(project.GetRoot()) : Runtime::SaveDirectory::ForProject(project.GetRoot());
        settings.window = project.GetWindowSettings();
        settings.window.mode = Framework::WindowMode::Windowed;
        settings.objectIds = IsAutomated() ? Framework::ObjectIds::Numbered : Framework::ObjectIds::Random;
        auto host = std::make_unique<Framework::GameHost>(settings);
        host->OnLevelClosing.Subscribe([this](Level::Level&)
        {
            if (m_renderContext)
            {
                m_renderContext->GetDevice().WaitIdle();
                m_renderContext->OnLevelClosed();
            }
        });
        host->OnLevelOpened.Subscribe([this](Level::Level&)
        {
            m_isPlayingEditedLevel = false;
            DropKeptChanges();
            m_context.GetLevelService().BumpLevelRevision();
        });
        return host;
    }

    bool PlaySession::Start()
    {
        Level::Level* edit = m_context.GetLevelService().GetEditLevel();
        if (!edit || IsActive())
        {
            return false;
        }
        m_keepChanges.clear();
        m_interruption.clear();
        m_context.GetRecoveryService().Write();
        Reflection::GameErrors::Take();
        Reflection::GameErrors::ForgetReported();
        m_isPlayingEditedLevel = true;
        bool started = RunGuarded([&]
        {
            std::unique_ptr<Level::Level> level = Level::LevelSerializer::CloneLevel(*edit);
            level->GetSettings().CopyFrom(edit->GetSettings(), level->GetSettings().GetAllocator());
            m_host = CreateHost();
            m_host->Start(std::move(level));
        });
        if (!started)
        {
            Abandon();
            return false;
        }
        Core::Log::Info(Text(EditorText::PlayModeStarted));
        HandleGameErrors();
        return IsActive();
    }

    void PlaySession::HandleGameErrors()
    {
        std::vector<Reflection::GameError> errors = Reflection::GameErrors::Take();
        if (errors.empty() || !IsActive())
        {
            return;
        }
        if (std::ranges::any_of(errors, [](const Reflection::GameError& error) { return error.kind == Reflection::GameErrorKind::Fault; }))
        {
            Abandon();
            return;
        }
        const Reflection::GameError& first = errors.front();
        GetLevel()->SetPaused(true);
        m_interruption = Text(EditorText::PlayModePausedByError, first.typeName);
        if (first.object.id.IsValid() && GetLevel()->FindObject(first.object.id))
        {
            m_context.GetSelectionService().Select(first.object.id);
        }
    }

    void PlaySession::AbandonLevelsExcept(const std::vector<Level::Level*>& existing)
    {
        for (Level::Level* level : Level::Level::GetAllLevels())
        {
            if (std::ranges::find(existing, level) == existing.end())
            {
                Level::Level::Abandon(*level);
            }
        }
    }

    void PlaySession::Abandon()
    {
        ReleaseView();
        if (m_host)
        {
            m_host->Abandon();
            m_host.reset();
        }
        Level::LevelObjectLibrary& library = Level::LevelObjectLibrary::Get();
        library.Abandon();
        if (!RunGuarded([&] { library.LoadForOpenLevels(); }))
        {
            library.Abandon();
        }
        UI::ScreenRenderer::Get().AbandonDocuments();
        Reflection::GameErrors::Take();
        DropKeptChanges();
        m_interruption = Text(EditorText::PlayModeStoppedByFault);
        m_context.GetLevelService().BumpLevelRevision();
        Core::Log::Warning(m_interruption);
    }

    void PlaySession::DropKeptChanges()
    {
        if (!m_keepChanges.empty())
        {
            Core::Log::Warning(Text(EditorText::KeptChangesLost));
            m_keepChanges.clear();
        }
    }

    void PlaySession::Stop()
    {
        if (!IsActive())
        {
            return;
        }
        std::unique_ptr<Level::Level> played;
        if (!RunGuarded([&] { played = m_host->Stop(); }))
        {
            Abandon();
            return;
        }
        m_host.reset();
        if (!RunGuarded([&] { ApplyKeptChanges(*played); }))
        {
            Level::Level::Abandon(*played);
            static_cast<void>(played.release());
            Abandon();
            return;
        }
        if (!RunGuarded([&] { played.reset(); }))
        {
            m_interruption = Text(EditorText::PlayModeStoppedByFault);
        }
        else
        {
            m_interruption.clear();
        }
        ReleaseView();
        m_keepChanges.clear();
        Reflection::GameErrors::Take();
        m_context.GetLevelService().BumpLevelRevision();
        Core::Log::Info(Text(EditorText::PlayModeStopped));
    }

    void PlaySession::Tick(float deltaTime)
    {
        if (!IsActive())
        {
            return;
        }
        if (!RunGuarded([&] { m_host->Update(deltaTime); }))
        {
            Abandon();
            return;
        }
        HandleGameErrors();
    }

    void PlaySession::SetPaused(bool paused)
    {
        if (IsActive())
        {
            GetLevel()->SetPaused(paused);
            m_interruption.clear();
        }
    }

    void PlaySession::Step()
    {
        if (!IsActive())
        {
            return;
        }
        if (!RunGuarded([&] { GetLevel()->Step(GetLevel()->GetFixedDeltaTime()); }))
        {
            Abandon();
            return;
        }
        HandleGameErrors();
    }

    void PlaySession::ToggleKeepChanges(const Core::Guid& id)
    {
        if (m_keepChanges.count(id))
        {
            m_keepChanges.erase(id);
        }
        else
        {
            m_keepChanges.insert(id);
        }
    }

    void PlaySession::ApplyKeptChanges(Level::Level& playedLevel)
    {
        Level::Level* edit = m_context.GetLevelService().GetEditLevel();
        if (!edit)
        {
            return;
        }
        for (const Core::Guid& id : m_keepChanges)
        {
            Level::LevelObject* played = playedLevel.FindObject(id);
            Level::LevelObject* original = edit->FindObject(id);
            if (!played || !original)
            {
                Core::Log::Warning(Text(EditorText::KeepChangesMissingObject));
                continue;
            }
            Serialization::JsonDocument before;
            ObjectEditService::Snapshot(*original, before);
            Serialization::JsonDocument after;
            ObjectEditService::Snapshot(*played, after);
            Core::Guid parent = original->GetParent() ? original->GetParent()->GetId() : Core::Guid{};
            std::optional<size_t> collection = m_context.GetLevelService().GetCollectionIndex(original->GetCollection());
            size_t sibling = original->GetSiblingIndex();
            m_context.GetObjectEditService().RestoreSnapshot(after, parent, collection, sibling);
            m_context.GetUndoService().RecordObjectChange(id, before, Text(EditorText::UndoKeepPlayModeChanges));
            Core::Log::Info(Text(EditorText::KeptPlayModeChanges, played->GetName()));
        }
    }
}
