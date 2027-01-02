#include "Level/Level.h"

#include "Level/ProfileMarkers.h"
#include "Reflection/GameCall.h"

#include <algorithm>

namespace DeimosForge::Level
{
    using Reflection::GameCall;
    using Reflection::GameCallback;

    namespace
    {
        constexpr int MaxFixedStepsPerFrame = 8;
        constexpr float MaxTickDeltaTime = 0.25f;
    }

    void Level::BeginPlay()
    {
        if (m_isPlaying)
        {
            return;
        }
        m_isPlaying = true;
        m_time = 0.0f;
        m_unscaledTime = 0.0f;
        m_fixedAccumulator = 0.0f;
        m_frameCount = 0;
        for (auto& subsystem : m_subsystems)
        {
            GameCall::Run(*subsystem, GameCallback::GameStart);
        }
        size_t count = m_objects.size();
        for (size_t i = 0; i < count && i < m_objects.size(); ++i)
        {
            ActivateForPlay(*m_objects[i]);
        }
        size_t engineCount = m_engineObjects.size();
        for (size_t i = 0; i < engineCount && i < m_engineObjects.size(); ++i)
        {
            LoadEngineObject(*m_engineObjects[i]);
        }
    }

    void Level::LoadEngineObject(Reflection::EngineObject& object)
    {
        Reflection::EngineObjectState& state = object.m_engineState;
        if (state.hasLoaded || state.isPendingDestroy)
        {
            return;
        }
        state.hasLoaded = true;
        state.isEnabledState = true;
        GameCall::Run(object, GameCallback::GameLoad);
    }

    void Level::StartObject(Reflection::EngineObject& object)
    {
        object.m_engineState.hasStarted = true;
        if (!GameCall::Run(object, GameCallback::GameStart))
        {
            object.m_engineState.hasStarted = false;
        }
    }

    void Level::RunPendingStarts()
    {
        Core::ProfileScope scope(ProfileMarkers::Starts);
        size_t count = m_objects.size();
        for (size_t i = 0; i < count && i < m_objects.size(); ++i)
        {
            LevelObject& object = *m_objects[i];
            if (object.m_engineState.isPendingDestroy || !object.m_engineState.isEnabledState)
            {
                continue;
            }
            if (!object.m_engineState.hasStarted)
            {
                StartObject(object);
            }
            for (size_t c = 0; c < object.m_components.size(); ++c)
            {
                LevelObjectComponent& component = *object.m_components[c];
                if (component.m_engineState.isEnabledState && !component.m_engineState.hasStarted && !component.m_engineState.isPendingDestroy)
                {
                    StartObject(component);
                }
            }
        }
        size_t engineCount = m_engineObjects.size();
        for (size_t i = 0; i < engineCount && i < m_engineObjects.size(); ++i)
        {
            Reflection::EngineObject* object = m_engineObjects[i].get();
            if (object && object->m_engineState.isEnabledState && !object->m_engineState.hasStarted && !object->m_engineState.isPendingDestroy)
            {
                StartObject(*object);
            }
        }
    }

    void Level::Update(float deltaTime)
    {
        if (!m_isPlaying)
        {
            return;
        }
        if (m_isPaused)
        {
            m_unscaledDeltaTime = deltaTime;
            m_deltaTime = 0.0f;
            FlushDestroyed();
            return;
        }
        Tick(deltaTime, TickMode::Running);
    }

    void Level::Step(float deltaTime)
    {
        if (m_isPlaying)
        {
            Tick(deltaTime, TickMode::Stepping);
        }
    }

    void Level::Tick(float deltaTime, TickMode mode)
    {
        Core::ProfileScope scope(ProfileMarkers::Update);
        deltaTime = std::clamp(deltaTime, 0.0f, MaxTickDeltaTime);
        m_unscaledDeltaTime = deltaTime;
        m_deltaTime = deltaTime * m_timeScale;
        m_unscaledTime += deltaTime;
        m_time += m_deltaTime;
        ++m_frameCount;

        RunPendingStarts();
        {
            Core::ProfileScope timers(ProfileMarkers::Timers);
            m_timers.Run();
        }
        RunFixedSteps(mode);
        {
            Core::ProfileScope updates(ProfileMarkers::Updates);
            DispatchUpdate(GameCallback::GameUpdate, m_deltaTime);
        }
        {
            Core::ProfileScope lateUpdates(ProfileMarkers::LateUpdates);
            DispatchUpdate(GameCallback::GameUpdateLate, m_deltaTime);
        }
        FlushDestroyed();
    }

    void Level::RunFixedSteps(TickMode mode)
    {
        Core::ProfileScope scope(ProfileMarkers::FixedSteps);
        m_fixedAccumulator += m_deltaTime;
        if (mode == TickMode::Stepping && m_fixedAccumulator < m_fixedDeltaTime)
        {
            m_fixedAccumulator = m_fixedDeltaTime;
        }
        int steps = 0;
        while (m_fixedAccumulator >= m_fixedDeltaTime && steps < MaxFixedStepsPerFrame)
        {
            for (auto& subsystem : m_subsystems)
            {
                GameCall::Invoke(*subsystem, GameCallback::PreFixedUpdate, [&] { subsystem->OnPreFixedUpdate(m_fixedDeltaTime); });
            }
            DispatchUpdate(GameCallback::GameUpdateFixed, m_fixedDeltaTime);
            m_fixedAccumulator -= m_fixedDeltaTime;
            ++steps;
        }
        if (steps == MaxFixedStepsPerFrame)
        {
            m_fixedAccumulator = std::min(m_fixedAccumulator, m_fixedDeltaTime);
        }
    }

    void Level::DispatchUpdate(GameCallback callback, float deltaTime)
    {
        size_t count = m_objects.size();
        for (size_t i = 0; i < count && i < m_objects.size(); ++i)
        {
            LevelObject& object = *m_objects[i];
            if (!IsUpdatable(object))
            {
                continue;
            }
            GameCall::RunUpdate(object, callback, deltaTime);
            for (size_t c = 0; c < object.m_components.size(); ++c)
            {
                LevelObjectComponent& component = *object.m_components[c];
                if (IsUpdatable(component))
                {
                    GameCall::RunUpdate(component, callback, deltaTime);
                }
            }
        }
        size_t engineCount = m_engineObjects.size();
        for (size_t i = 0; i < engineCount && i < m_engineObjects.size(); ++i)
        {
            Reflection::EngineObject* object = m_engineObjects[i].get();
            if (object && IsUpdatable(*object))
            {
                GameCall::RunUpdate(*object, callback, deltaTime);
            }
        }
        for (auto& subsystem : m_subsystems)
        {
            GameCall::RunUpdate(*subsystem, callback, deltaTime);
        }
    }

    bool Level::IsUpdatable(const Reflection::EngineObject& object)
    {
        const Reflection::EngineObjectState& state = object.m_engineState;
        return state.isEnabledState && state.hasStarted && !state.isPendingDestroy;
    }

    void Level::EndPlay()
    {
        if (!m_isPlaying || m_isEnding)
        {
            return;
        }
        m_isEnding = true;
        FlushDestroyed();
        for (size_t i = m_engineObjects.size(); i-- > 0;)
        {
            Reflection::EngineObject& object = *m_engineObjects[i];
            if (object.m_engineState.hasLoaded)
            {
                object.m_engineState.isEnabledState = false;
                GameCall::Run(object, GameCallback::GameEnd);
            }
        }
        for (size_t i = m_engineObjects.size(); i-- > 0;)
        {
            Reflection::EngineObject& object = *m_engineObjects[i];
            if (object.m_engineState.hasLoaded)
            {
                GameCall::Run(object, GameCallback::Destroy);
            }
        }
        for (size_t i = 0; i < m_objects.size(); ++i)
        {
            LevelObject& object = *m_objects[i];
            for (size_t c = 0; c < object.m_components.size(); ++c)
            {
                LevelObjectComponent& component = *object.m_components[c];
                if (component.m_engineState.isEnabledState)
                {
                    component.m_engineState.isEnabledState = false;
                    GameCall::Run(component, GameCallback::Disable);
                }
            }
            if (object.m_engineState.isEnabledState)
            {
                object.m_engineState.isEnabledState = false;
                GameCall::Run(object, GameCallback::Disable);
            }
        }
        for (size_t i = 0; i < m_objects.size(); ++i)
        {
            LevelObject& object = *m_objects[i];
            if (!object.m_engineState.hasLoaded)
            {
                continue;
            }
            GameCall::Run(object, GameCallback::GameEnd);
            for (size_t c = 0; c < object.m_components.size(); ++c)
            {
                LevelObjectComponent& component = *object.m_components[c];
                if (component.m_engineState.hasLoaded)
                {
                    GameCall::Run(component, GameCallback::GameEnd);
                }
            }
        }
        for (size_t i = 0; i < m_objects.size(); ++i)
        {
            LevelObject& object = *m_objects[i];
            for (size_t c = 0; c < object.m_components.size(); ++c)
            {
                LevelObjectComponent& component = *object.m_components[c];
                if (component.m_engineState.hasLoaded)
                {
                    GameCall::Run(component, GameCallback::Destroy);
                }
            }
            if (object.m_engineState.hasLoaded)
            {
                GameCall::Run(object, GameCallback::Destroy);
            }
        }
        for (auto& subsystem : m_subsystems)
        {
            GameCall::Run(*subsystem, GameCallback::GameEnd);
        }
        m_timers.Clear();
        DiscardDestroyed();
        m_isEnding = false;
        m_isPlaying = false;
    }
}
