#include "Level/Level.h"

#include "Reflection/GameCall.h"

namespace DeimosForge::Level
{
    using Reflection::GameCall;
    using Reflection::GameCallback;

    void Level::LoadComponent(LevelObjectComponent& component)
    {
        if (component.m_engineState.hasLoaded || component.m_engineState.isPendingDestroy)
        {
            return;
        }
        component.m_engineState.hasLoaded = true;
        GameCall::Run(component, GameCallback::GameLoad);
    }

    void Level::ApplyEnabledState(LevelObject& object, EnabledNotification notification)
    {
        auto shouldEnableObject = [&] { return object.IsActiveInHierarchy() && !object.m_engineState.isPendingDestroy; };
        if (shouldEnableObject() && !object.m_engineState.hasLoaded && m_isPlaying)
        {
            object.m_engineState.hasLoaded = true;
            GameCall::Run(object, GameCallback::GameLoad);
        }
        bool objectEnabled = shouldEnableObject();
        if (objectEnabled != object.m_engineState.isEnabledState)
        {
            object.m_engineState.isEnabledState = objectEnabled;
            if (notification == EnabledNotification::Notify && m_isPlaying)
            {
                if (objectEnabled)
                {
                    GameCall::Run(object, GameCallback::Enable);
                }
                else
                {
                    GameCall::Run(object, GameCallback::Disable);
                }
            }
        }
        for (size_t i = 0; i < object.m_components.size(); ++i)
        {
            LevelObjectComponent& component = *object.m_components[i];
            auto shouldEnableComponent = [&] { return shouldEnableObject() && component.m_state.isEnabled && !component.m_engineState.isPendingDestroy; };
            if (shouldEnableComponent() && m_isPlaying)
            {
                LoadComponent(component);
            }
            bool componentEnabled = shouldEnableComponent();
            if (componentEnabled != component.m_engineState.isEnabledState)
            {
                component.m_engineState.isEnabledState = componentEnabled;
                if (notification == EnabledNotification::Notify && m_isPlaying)
                {
                    if (componentEnabled)
                    {
                        GameCall::Run(component, GameCallback::Enable);
                    }
                    else
                    {
                        GameCall::Run(component, GameCallback::Disable);
                    }
                }
            }
        }
    }

    void Level::RefreshEnabledState(LevelObject& object)
    {
        ApplyEnabledState(object, EnabledNotification::Notify);
        std::vector<LevelObject*> children = object.m_children;
        for (LevelObject* child : children)
        {
            RefreshEnabledState(*child);
        }
    }

    void Level::NotifyComponentAdded(LevelSubsystem& subsystem, LevelObjectComponent& component)
    {
        GameCall::Invoke(subsystem, GameCallback::ComponentAdded, [&] { subsystem.OnComponentAdded(component); });
    }

    void Level::NotifyComponentRemoved(LevelSubsystem& subsystem, LevelObjectComponent& component)
    {
        GameCall::Invoke(subsystem, GameCallback::ComponentRemoved, [&] { subsystem.OnComponentRemoved(component); });
    }

    void Level::NotifyComponentAdded(LevelObjectComponent& component)
    {
        for (auto& subsystem : m_subsystems)
        {
            NotifyComponentAdded(*subsystem, component);
        }
    }

    void Level::NotifyComponentRemoved(LevelObjectComponent& component)
    {
        for (auto& subsystem : m_subsystems)
        {
            NotifyComponentRemoved(*subsystem, component);
        }
    }

    void Level::OnComponentAttached(LevelObjectComponent& component)
    {
        NotifyComponentAdded(component);
        GameCall::Run(component, GameCallback::Initialize);
        if (m_isPlaying && component.m_owner)
        {
            ApplyEnabledState(*component.m_owner, EnabledNotification::Notify);
        }
    }

    void Level::RemoveComponent(LevelObjectComponent& component)
    {
        if (component.m_engineState.isPendingDestroy)
        {
            return;
        }
        if (m_isPlaying)
        {
            component.m_engineState.isPendingDestroy = true;
            m_pendingComponentDestroy.push_back(&component);
            return;
        }
        LevelObject* owner = component.m_owner;
        NotifyComponentRemoved(component);
        GameCall::Delete(owner->DetachComponent(&component));
    }

    void Level::AttachComponent(LevelObject& object, std::unique_ptr<LevelObjectComponent> component, std::optional<size_t> position)
    {
        object.AttachComponent(std::move(component), position);
    }
}
