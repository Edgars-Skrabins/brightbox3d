#pragma once

#include "Framework/GameModeBase.h"
#include "Level/LevelObject.h"
#include "Level/LevelSubsystem.h"
#include "Reflection/GameCallback.h"

#include <vector>

namespace BrightBox3D::Tests
{
    BrightEnum()
    enum class FailureKind
    {
        None,
        StandardException,
        UnknownException,
        NullPointer,
        Assertion,
        StackOverflow,
        DivisionByZero,
        PureVirtualCall,
        Terminate,
        Abort
    };

    void Fail(FailureKind kind);

    struct FailurePlan
    {
        FailureKind kind = FailureKind::None;
        Reflection::GameCallback callback = Reflection::GameCallback::Count;
        std::vector<Reflection::GameCallback> calls;

        static FailurePlan& Get();
        void Arm(FailureKind failure, Reflection::GameCallback at);
        void Reset();
        void Visit(Reflection::GameCallback at);
    };

    BrightClass()
    class FailingComponent : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        FailingComponent();
        ~FailingComponent() override;

        void OnInitialize() override;
        void OnGameLoad() override;
        void OnGameStart() override;
        void OnGameUpdate(float deltaTime) override;
        void OnGameUpdateFixed(float fixedDeltaTime) override;
        void OnGameUpdateLate(float deltaTime) override;
        void OnEnable() override;
        void OnDisable() override;
        void OnGameEnd() override;
        void OnDestroy() override;
        void OnCollisionEnter(const CollisionInfo& collision) override;
        void OnPropertiesChanged() override;

        BrightProperty(.edit = Edit::Anywhere)
        float m_value = 1.0f;
    };

    BrightClass()
    class FailingGameMode : public Framework::GameModeBase
    {
        BrightBody()
    public:
        void SpawnPlayer(Framework::PlayerController& controller) override;
    };

    BrightClass()
    class FailingSubsystem : public Level::LevelSubsystem
    {
        BrightBody()
    public:
        using LevelSubsystem::LevelSubsystem;

        void OnPreFixedUpdate(float fixedDeltaTime) override;
        void OnComponentAdded(Level::LevelObjectComponent& component) override;
        void OnComponentRemoved(Level::LevelObjectComponent& component) override;
    };
}
