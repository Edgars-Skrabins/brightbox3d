#include "Level/GameErrorTestTypes.h"

#include "Core/Assert.h"

#include <cstdlib>
#include <exception>
#include <stdexcept>

namespace BrightBox3D::Tests
{
    using Reflection::GameCallback;

    namespace
    {
        class PureBase
        {
        public:
            PureBase() { CallIndirectly(); }
            virtual ~PureBase() = default;
            virtual void Missing() = 0;

        private:
            void CallIndirectly() { Missing(); }
        };

        class PureDerived : public PureBase
        {
        public:
            void Missing() override {}
        };

        volatile int s_zero = 0;
        volatile int s_sink = 0;
        int* volatile s_nullPointer = nullptr;

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4717)
#endif
        int Recurse(int depth)
        {
            volatile char padding[1024];
            padding[depth % 1024] = static_cast<char>(depth);
            return Recurse(depth + 1) + padding[depth % 512];
        }
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
    }

    void Fail(FailureKind kind)
    {
        switch (kind)
        {
        case FailureKind::None:
            break;
        case FailureKind::StandardException:
            throw std::runtime_error("broken on purpose");
        case FailureKind::UnknownException:
            throw 42;
        case FailureKind::NullPointer:
            *s_nullPointer = 1;
            break;
        case FailureKind::Assertion:
            BrightAssert(s_zero == 1, "Assertion on purpose");
            break;
        case FailureKind::StackOverflow:
            s_sink = Recurse(0);
            break;
        case FailureKind::DivisionByZero:
            s_sink = 1 / s_zero;
            break;
        case FailureKind::PureVirtualCall:
            PureDerived();
            break;
        case FailureKind::Terminate:
            std::terminate();
        case FailureKind::Abort:
            std::abort();
        }
    }

    FailurePlan& FailurePlan::Get()
    {
        static FailurePlan plan;
        return plan;
    }

    void FailurePlan::Arm(FailureKind failure, GameCallback at)
    {
        kind = failure;
        callback = at;
        calls.clear();
    }

    void FailurePlan::Reset()
    {
        Arm(FailureKind::None, GameCallback::Count);
    }

    void FailurePlan::Visit(GameCallback at)
    {
        calls.push_back(at);
        if (at == callback)
        {
            Fail(kind);
        }
    }

    FailingComponent::FailingComponent() { FailurePlan::Get().Visit(GameCallback::Constructor); }

    FailingComponent::~FailingComponent()
    {
        FailurePlan& plan = FailurePlan::Get();
        if (plan.callback == GameCallback::Destructor && plan.kind != FailureKind::StandardException && plan.kind != FailureKind::UnknownException)
        {
            Fail(plan.kind);
        }
    }

    void FailingSubsystem::OnPreFixedUpdate(float fixedDeltaTime) { FailurePlan::Get().Visit(GameCallback::PreFixedUpdate); }
    void FailingSubsystem::OnComponentAdded(Level::LevelObjectComponent& component) { FailurePlan::Get().Visit(GameCallback::ComponentAdded); }
    void FailingSubsystem::OnComponentRemoved(Level::LevelObjectComponent& component) { FailurePlan::Get().Visit(GameCallback::ComponentRemoved); }

    void FailingComponent::OnInitialize() { FailurePlan::Get().Visit(GameCallback::Initialize); }
    void FailingComponent::OnGameLoad() { FailurePlan::Get().Visit(GameCallback::GameLoad); }
    void FailingComponent::OnGameStart() { FailurePlan::Get().Visit(GameCallback::GameStart); }
    void FailingComponent::OnGameUpdate(float deltaTime) { FailurePlan::Get().Visit(GameCallback::GameUpdate); }
    void FailingComponent::OnGameUpdateFixed(float fixedDeltaTime) { FailurePlan::Get().Visit(GameCallback::GameUpdateFixed); }
    void FailingComponent::OnGameUpdateLate(float deltaTime) { FailurePlan::Get().Visit(GameCallback::GameUpdateLate); }
    void FailingComponent::OnEnable() { FailurePlan::Get().Visit(GameCallback::Enable); }
    void FailingComponent::OnDisable() { FailurePlan::Get().Visit(GameCallback::Disable); }
    void FailingComponent::OnGameEnd() { FailurePlan::Get().Visit(GameCallback::GameEnd); }
    void FailingComponent::OnDestroy() { FailurePlan::Get().Visit(GameCallback::Destroy); }
    void FailingComponent::OnCollisionEnter(const CollisionInfo& collision) { FailurePlan::Get().Visit(GameCallback::CollisionEnter); }
    void FailingComponent::OnPropertiesChanged() { FailurePlan::Get().Visit(GameCallback::PropertiesChanged); }
    void FailingGameMode::SpawnPlayer(Framework::PlayerController& controller) { FailurePlan::Get().Visit(GameCallback::GameModeSetup); }
}
