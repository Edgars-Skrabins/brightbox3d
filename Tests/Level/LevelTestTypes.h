#pragma once

#include "Level/LevelObject.h"
#include "Level/LevelSubsystem.h"
#include "Level/ObjectReference.h"
#include "TestCategories.h"

#include <gtest/gtest.h>

#include <functional>
#include <string>
#include <vector>

namespace DeimosForge::Tests
{
    std::vector<std::string>& LifecycleLog();

    DeimosClass()
    class RecordingComponent : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnInitialize() override { Record("Initialize"); }
        void OnGameLoad() override { Record("Load"); }
        void OnGameStart() override { Record("Start"); }
        void OnGameUpdate(float deltaTime) override { ++m_updates; }
        void OnGameUpdateFixed(float fixedDeltaTime) override { ++m_fixedUpdates; }
        void OnGameUpdateLate(float deltaTime) override { ++m_lateUpdates; }
        void OnEnable() override { Record("Enable"); }
        void OnDisable() override { Record("Disable"); }
        void OnGameEnd() override { Record("End"); }
        void OnDestroy() override { Record("Destroy"); }

        int m_updates = 0;
        int m_fixedUpdates = 0;
        int m_lateUpdates = 0;

        DeimosProperty(.edit = Edit::Anywhere)
        std::string m_label = "component";

        DeimosProperty(.edit = Edit::Anywhere)
        float m_power = 1.0f;

    private:
        void Record(const std::string& event) { LifecycleLog().push_back(m_label + ":" + event); }
    };

    DeimosClass()
    class ReferencingComponent : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        DeimosProperty(.edit = Edit::Anywhere)
        Level::ObjectReference<Level::LevelObject> m_target;

        DeimosProperty(.edit = Edit::Anywhere)
        std::vector<Level::ObjectReference<Level::LevelObject>> m_targets;
    };

    DeimosClass()
    class TestPlayer : public Level::LevelObject
    {
        DeimosBody()
    public:
        void OnGameLoad() override { LifecycleLog().push_back("Player:Load"); }
        void OnGameStart() override { LifecycleLog().push_back("Player:Start"); }
        void OnGameUpdate(float deltaTime) override { m_elapsed += deltaTime; }
        void OnGameEnd() override { LifecycleLog().push_back("Player:End"); }
        void OnDestroy() override { LifecycleLog().push_back("Player:Destroy"); }

        float m_elapsed = 0.0f;

        DeimosProperty(.edit = Edit::DefaultsOnly, .category = Movement)
        float m_moveSpeed = 600.0f;

        DeimosProperty(.edit = Edit::Anywhere)
        int m_lives = 3;
    };

    DeimosClass()
    class DestroysOwnerAtGameEnd : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnGameEnd() override
        {
            GetOwner()->Destroy();
            LifecycleLog().push_back("DestroysOwner:End");
        }
        void OnDestroy() override { LifecycleLog().push_back("DestroysOwner:Destroy"); }
    };

    DeimosClass()
    class RemovesItselfOnDisable : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnDisable() override
        {
            GetOwner()->RemoveComponent(this);
            LifecycleLog().push_back("RemovesItself:Disable");
        }
    };

    DeimosClass()
    class AddsComponentsOnInitialize : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        static constexpr int AddedCount = 16;

        void OnInitialize() override
        {
            for (int i = 0; i < AddedCount; ++i)
            {
                EXPECT_TRUE(GetOwner()->AddComponent<RecordingComponent>());
            }
        }
    };

    DeimosClass()
    class CreatesChildOnDestroy : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnDestroy() override;

        Level::LevelObject* m_childParent = nullptr;
    };

    DeimosClass()
    class RespawnsItselfOnDestroy : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnDestroy() override;
    };

    DeimosClass()
    class RunsActionOnDestroy : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnDestroy() override { m_action(); }

        std::function<void()> m_action;
    };

    DeimosClass()
    class RunsActionOnActivation : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnGameLoad() override { Run(m_loadAction); }
        void OnEnable() override { Run(m_enableAction); }

        std::function<void(LevelObjectComponent&)> m_loadAction;
        std::function<void(LevelObjectComponent&)> m_enableAction;

    private:
        void Run(const std::function<void(LevelObjectComponent&)>& action)
        {
            if (action)
            {
                action(*this);
            }
        }
    };

    DeimosClass()
    class CreatesRootOnDestroy : public Level::LevelObjectComponent
    {
        DeimosBody()
    public:
        void OnDestroy() override;

        bool m_isRepeating = false;
    };

    DeimosClass()
    class ComponentTracker : public Level::LevelSubsystem
    {
        DeimosBody()
    public:
        using LevelSubsystem::LevelSubsystem;

        void CarryReferences(Reflection::ReferenceCarrier& carrier) override { carrier.Carry(m_target); }
        void OnComponentAdded(Level::LevelObjectComponent& component) override { m_components.push_back(&component); }
        void OnComponentRemoved(Level::LevelObjectComponent& component) override { std::erase(m_components, &component); }

        Level::LevelObject* m_target = nullptr;
        std::vector<Level::LevelObjectComponent*> m_components;

        DeimosProperty(.edit = Edit::Anywhere)
        int m_score = 0;
    };

    DeimosClass()
    class TransformHolder : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        void CarryReferences(Reflection::ReferenceCarrier& carrier) override { carrier.CarryAll(m_transforms); }

        std::vector<Level::Transform*> m_transforms;
    };

    DeimosClass()
    class CreatesObjectsAtGameEnd : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        static constexpr int CreatedCount = 16;

        void OnGameEnd() override;
    };

    DeimosClass()
    class TestRules : public Reflection::EngineObject
    {
        DeimosBody()
    public:
        void CarryReferences(Reflection::ReferenceCarrier& carrier) override
        {
            carrier.Carry(m_target);
            carrier.Carry(m_player);
        }

        Level::LevelObject* m_target = nullptr;
        TestPlayer* m_player = nullptr;

        DeimosProperty(.edit = Edit::Anywhere)
        int m_score = 0;
    };
}
