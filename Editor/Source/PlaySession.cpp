#include "PlaySession.h"

#include "Core/Log.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Level/LevelSerializer.h"
#include "Runtime/RenderContext.h"
#include "UI/ScreenRenderer.h"

#include <algorithm>

namespace DeimosForge::Editor
{
    namespace
    {
        void AbandonLevelsExcept(const std::vector<Level::Level*>& existing)
        {
            for (Level::Level* level : Level::Level::GetAllLevels())
            {
                if (std::ranges::find(existing, level) == existing.end())
                {
                    Level::Level::Abandon(*level);
                }
            }
        }
    }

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
        std::vector<Level::Level*> existing = Level::Level::GetAllLevels();
        bool started = RunGuarded([&]
        {
            m_level = Level::LevelSerializer::CloneLevel(*edit);
            m_level->GetSettings().CopyFrom(edit->GetSettings(), m_level->GetSettings().GetAllocator());
            BeginGame();
        });
        if (!started)
        {
            AbandonLevelsExcept(existing);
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
        m_level->SetPaused(true);
        m_interruption = Text(EditorText::PlayModePausedByError, first.typeName);
        if (first.object.id.IsValid() && m_level->FindObject(first.object.id))
        {
            m_context.GetSelectionService().Select(first.object.id);
        }
    }

    void PlaySession::Abandon()
    {
        ReleaseView();
        if (m_level)
        {
            Level::Level::Abandon(*m_level);
            static_cast<void>(m_level.release());
        }
        Level::LevelObjectLibrary::Get().Abandon();
        UI::ScreenRenderer::Get().AbandonDocuments();
        Reflection::GameErrors::Take();
        if (!m_keepChanges.empty())
        {
            Core::Log::Warning(Text(EditorText::KeptChangesLost));
            m_keepChanges.clear();
        }
        m_interruption = Text(EditorText::PlayModeStoppedByFault);
        m_context.GetLevelService().BumpLevelRevision();
        Core::Log::Warning(m_interruption);
    }

    void PlaySession::BeginGame()
    {
        m_level->BeginPlay();
    }

    void PlaySession::Stop()
    {
        if (!IsActive())
        {
            return;
        }
        bool ended = RunGuarded([&]
        {
            if (m_renderContext)
            {
                m_renderContext->OnLevelClosed();
            }
            m_level->EndPlay();
        });
        if (!ended)
        {
            Abandon();
            return;
        }
        std::unique_ptr<Level::Level> played = std::move(m_level);
        if (!RunGuarded([&] { ApplyKeptChanges(*played); }))
        {
            m_level = std::move(played);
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
        if (!RunGuarded([&] { m_level->Update(deltaTime); }))
        {
            Abandon();
            return;
        }
        HandleGameErrors();
    }

    void PlaySession::SetPaused(bool paused)
    {
        if (m_level)
        {
            m_level->SetPaused(paused);
            m_interruption.clear();
        }
    }

    void PlaySession::Step()
    {
        if (!m_level)
        {
            return;
        }
        if (!RunGuarded([&] { m_level->Step(m_level->GetFixedDeltaTime()); }))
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
