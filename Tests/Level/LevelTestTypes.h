#pragma once

#include "Level/LevelObject.h"
#include "Level/ObjectReference.h"
#include "TestCategories.h"

#include <gtest/gtest.h>

#include <functional>
#include <string>
#include <vector>

namespace DeimosForge::Tests
{
    std::vector<std::string>& LifecycleLog();

    BrightClass()
    class RecordingComponent : public Level::LevelObjectComponent
    {
        BrightBody()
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

        BrightProperty(.edit = Edit::Anywhere)
        std::string m_label = "component";

        BrightProperty(.edit = Edit::Anywhere)
        float m_power = 1.0f;

    private:
        void Record(const std::string& event) { LifecycleLog().push_back(m_label + ":" + event); }
    };

    BrightClass()
    class ReferencingComponent : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        BrightProperty(.edit = Edit::Anywhere)
        Level::ObjectReference<Level::LevelObject> m_target;

        BrightProperty(.edit = Edit::Anywhere)
        std::vector<Level::ObjectReference<Level::LevelObject>> m_targets;
    };

    BrightClass()
    class TestPlayer : public Level::LevelObject
    {
        BrightBody()
    public:
        void OnGameLoad() override { LifecycleLog().push_back("Player:Load"); }
        void OnGameStart() override { LifecycleLog().push_back("Player:Start"); }
        void OnGameUpdate(float deltaTime) override { m_elapsed += deltaTime; }
        void OnGameEnd() override { LifecycleLog().push_back("Player:End"); }
        void OnDestroy() override { LifecycleLog().push_back("Player:Destroy"); }

        float m_elapsed = 0.0f;

        BrightProperty(.edit = Edit::DefaultsOnly, .category = Movement)
        float m_moveSpeed = 600.0f;

        BrightProperty(.edit = Edit::Anywhere)
        int m_lives = 3;
    };

    BrightClass()
    class DestroysOwnerAtGameEnd : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnGameEnd() override
        {
            GetOwner()->Destroy();
            LifecycleLog().push_back("DestroysOwner:End");
        }
        void OnDestroy() override { LifecycleLog().push_back("DestroysOwner:Destroy"); }
    };

    BrightClass()
    class RemovesItselfOnDisable : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnDisable() override
        {
            GetOwner()->RemoveComponent(this);
            LifecycleLog().push_back("RemovesItself:Disable");
        }
    };

    BrightClass()
    class AddsComponentsOnInitialize : public Level::LevelObjectComponent
    {
        BrightBody()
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

    BrightClass()
    class CreatesChildOnDestroy : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnDestroy() override;

        Level::LevelObject* m_childParent = nullptr;
    };

    BrightClass()
    class RespawnsItselfOnDestroy : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnDestroy() override;
    };

    BrightClass()
    class RunsActionOnDestroy : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnDestroy() override { m_action(); }

        std::function<void()> m_action;
    };

    BrightClass()
    class RunsActionOnActivation : public Level::LevelObjectComponent
    {
        BrightBody()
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

    BrightClass()
    class CreatesRootOnDestroy : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnDestroy() override;

        bool m_isRepeating = false;
    };

    BrightClass()
    class CreatesObjectsAtGameEnd : public Reflection::EngineObject
    {
        BrightBody()
    public:
        static constexpr int CreatedCount = 16;

        void OnGameEnd() override;
    };

    BrightClass()
    class TestRules : public Reflection::EngineObject
    {
        BrightBody()
    public:
        void CarryReferences(Reflection::ReferenceCarrier& carrier) override { carrier.Carry(m_target); }

        Level::LevelObject* m_target = nullptr;

        BrightProperty(.edit = Edit::Anywhere)
        int m_score = 0;
    };
}
