#pragma once

#include "Core/Guid.h"
#include "Level/Level.h"
#include "Reflection/GameCall.h"

#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace DeimosForge::Runtime
{
    class RenderContext;
}

namespace DeimosForge::Editor
{
    class EditorContext;

    class PlaySession
    {
    public:
        explicit PlaySession(EditorContext& context, Runtime::RenderContext* renderContext = nullptr);
        virtual ~PlaySession();

        virtual bool Start();
        virtual void Stop();
        virtual void Tick(float deltaTime);
        virtual bool WantsStop() const { return false; }

        bool IsActive() const { return m_level != nullptr; }
        Level::Level* GetLevel() const { return m_level.get(); }
        bool IsPaused() const { return m_level && m_level->IsPaused(); }
        void SetPaused(bool paused);
        const std::string& GetInterruption() const { return m_interruption; }
        void Step();

        void ToggleKeepChanges(const Core::Guid& id);
        bool IsKeepingChanges(const Core::Guid& id) const { return m_keepChanges.count(id) > 0; }

    protected:
        virtual void BeginGame();
        virtual void ReleaseView() {}
        void HandleGameErrors();
        void Abandon();
        static void AbandonLevelsExcept(const std::vector<Level::Level*>& existing);

        template <typename Function>
        bool RunGuarded(Function&& step)
        {
            std::vector<Level::Level*> existing = Level::Level::GetAllLevels();
            if (std::optional<Core::Fault> fault = Core::FaultGuard::Run(step))
            {
                AbandonLevelsExcept(existing);
                Reflection::GameCall::ReportStepFault(*fault);
                return false;
            }
            return true;
        }
        void ApplyKeptChanges(Level::Level& playedLevel);

        EditorContext& m_context;
        Runtime::RenderContext* m_renderContext;
        std::unique_ptr<Level::Level> m_level;
        std::unordered_set<Core::Guid> m_keepChanges;
        std::string m_interruption;
    };
}
