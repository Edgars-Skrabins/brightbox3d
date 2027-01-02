#include "Core/Log.h"
#include "Level/GameErrorTestTypes.h"
#include "Level/Level.h"
#include "Level/LevelSerializer.h"
#include "Level/LevelSubsystem.h"
#include "Level/LevelTestTypes.h"
#include "Level/MissingComponent.h"
#include "Reflection/GameCall.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <thread>
#include <tuple>

using namespace DeimosForge;
using Level::LevelObject;
using Reflection::GameCallback;
using Reflection::GameErrorKind;
using Reflection::GameErrors;
using Tests::FailingComponent;
using Tests::FailurePlan;
using Tests::FailureKind;

namespace
{
    class GameErrorFixture : public ::testing::Test
    {
    protected:
        void SetUp() override { Clear(); }
        void TearDown() override { Clear(); }

        static void Clear()
        {
            FailurePlan::Get().Reset();
            GameErrors::Take();
            GameErrors::ForgetReported();
        }

        static LevelObject* AddFailing(Level::Level& level, const std::string& name = "Broken")
        {
            LevelObject* object = *level.CreateObject(LevelObject::StaticType());
            object->SetName(name);
            EXPECT_TRUE(object->AddComponent<FailingComponent>());
            return object;
        }

        static size_t CallsTo(GameCallback callback)
        {
            const auto& calls = FailurePlan::Get().calls;
            return static_cast<size_t>(std::count(calls.begin(), calls.end(), callback));
        }
    };

    class ThrowingCallbackTests : public GameErrorFixture, public ::testing::WithParamInterface<GameCallback>
    {
    };

    class FailingSubsystemTests : public GameErrorFixture, public ::testing::WithParamInterface<std::tuple<GameCallback, FailureKind>>
    {
    protected:
        void SetUp() override
        {
            GameErrorFixture::SetUp();
            Level::LevelSubsystemRegistry::Register<Tests::FailingSubsystem>();
        }

        void TearDown() override
        {
            Level::LevelSubsystemRegistry::Unregister(Tests::FailingSubsystem::StaticType());
            GameErrorFixture::TearDown();
        }
    };
}

TEST_P(ThrowingCallbackTests, NamesTheObjectAndKeepsTheOthersRunning)
{
    Level::Level level;
    LevelObject* broken = AddFailing(level);
    LevelObject* healthy = *level.CreateObject(LevelObject::StaticType());
    Tests::RecordingComponent* recorder = *healthy->AddComponent<Tests::RecordingComponent>();
    FailurePlan::Get().Arm(FailureKind::StandardException, GetParam());
    level.BeginPlay();
    for (int frame = 0; frame < 3; ++frame)
    {
        level.Update(level.GetFixedDeltaTime() * 1.5f);
    }
    if (GetParam() == GameCallback::Disable)
    {
        broken->SetActive(false);
    }
    EXPECT_EQ(recorder->m_updates, 3);
    level.EndPlay();
    std::vector<Reflection::GameError> errors = GameErrors::Take();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0].kind, GameErrorKind::Exception);
    EXPECT_EQ(errors[0].callback, GetParam());
    EXPECT_EQ(errors[0].object.id, broken->GetId());
    EXPECT_EQ(errors[0].object.name, "Broken");
    EXPECT_EQ(errors[0].typeName, "FailingComponent");
    EXPECT_EQ(errors[0].message, "broken on purpose");
    EXPECT_EQ(CallsTo(GetParam()), 1u);
    EXPECT_EQ(CallsTo(GameCallback::GameEnd), 1u);
    EXPECT_EQ(CallsTo(GameCallback::Destroy), 1u);
}

INSTANTIATE_TEST_SUITE_P(EveryCallback, ThrowingCallbackTests, ::testing::Values(GameCallback::GameLoad, GameCallback::Enable, GameCallback::GameStart, GameCallback::GameUpdate, GameCallback::GameUpdateFixed, GameCallback::GameUpdateLate, GameCallback::Disable, GameCallback::GameEnd, GameCallback::Destroy),
    [](const ::testing::TestParamInfo<GameCallback>& info) { return std::string(Reflection::GameCallbackName(info.param)); });

TEST_P(FailingSubsystemTests, IsContainedAndTheOthersKeepRunning)
{
    auto [callback, kind] = GetParam();
    Level::Level level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    Tests::RecordingComponent* recorder = *object->AddComponent<Tests::RecordingComponent>();
    FailurePlan::Get().Arm(kind, callback);
    level.BeginPlay();
    LevelObject* extra = *level.CreateObject(LevelObject::StaticType());
    ASSERT_TRUE(extra->AddComponent<Tests::RecordingComponent>());
    level.DestroyObject(extra);
    for (int frame = 0; frame < 3; ++frame)
    {
        level.Update(level.GetFixedDeltaTime() * 1.5f);
    }
    EXPECT_GT(recorder->m_fixedUpdates, 1);
    std::vector<Reflection::GameError> errors = GameErrors::Take();
    ASSERT_FALSE(errors.empty());
    EXPECT_EQ(errors[0].callback, callback);
    EXPECT_EQ(errors[0].typeName, "FailingSubsystem");
    if (!Reflection::RunsAfterFailure(callback))
    {
        EXPECT_EQ(CallsTo(callback), 1u);
    }
    FailurePlan::Get().Reset();
}

INSTANTIATE_TEST_SUITE_P(EveryHook, FailingSubsystemTests, ::testing::Combine(::testing::Values(GameCallback::PreFixedUpdate, GameCallback::ComponentAdded, GameCallback::ComponentRemoved), ::testing::Values(FailureKind::StandardException, FailureKind::NullPointer)));

TEST_F(GameErrorFixture, FailedConstructorReturnsAnError)
{
    Level::Level level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    for (FailureKind kind : { FailureKind::StandardException, FailureKind::NullPointer })
    {
        GameErrors::ForgetReported();
        FailurePlan::Get().Arm(kind, GameCallback::Constructor);
        EXPECT_FALSE(object->AddComponent<FailingComponent>());
        EXPECT_TRUE(object->GetComponents().empty());
        std::vector<Reflection::GameError> errors = GameErrors::Take();
        ASSERT_EQ(errors.size(), 1u);
        EXPECT_EQ(errors[0].callback, GameCallback::Constructor);
        EXPECT_EQ(errors[0].typeName, "FailingComponent");
    }
}

TEST_F(GameErrorFixture, FailedConstructorWhileLoadingKeepsTheData)
{
    Level::Level level;
    LevelObject* object = AddFailing(level);
    object->GetComponent<FailingComponent>()->m_value = 7.0f;
    Serialization::JsonDocument saved;
    Level::LevelSerializer::WriteObject(*object, saved, saved.GetAllocator());

    Level::Level reloaded;
    FailurePlan::Get().Arm(FailureKind::StandardException, GameCallback::Constructor);
    LevelObject* loaded = Level::LevelSerializer::ReadObject(reloaded, nullptr, nullptr, saved);
    ASSERT_NE(loaded, nullptr);
    ASSERT_EQ(loaded->GetComponents().size(), 1u);
    EXPECT_TRUE(loaded->GetComponents()[0]->IsA<Level::MissingComponent>());
    Serialization::JsonDocument again;
    Level::LevelSerializer::WriteObject(*loaded, again, again.GetAllocator());
    EXPECT_EQ(Serialization::WriteJson(saved, Serialization::JsonFormat::Compact), Serialization::WriteJson(again, Serialization::JsonFormat::Compact));
}

TEST_F(GameErrorFixture, FaultsWhileEditingAreContainedOneCallAtATime)
{
    Level::Level level;
    LevelObject* object = AddFailing(level);
    FailurePlan::Get().Arm(FailureKind::NullPointer, GameCallback::PropertiesChanged);
    FailingComponent& component = *object->GetComponent<FailingComponent>();
    component.m_value = 5.0f;
    EXPECT_FALSE(Reflection::GameCall::Run(component, GameCallback::PropertiesChanged));
    EXPECT_EQ(component.m_value, 5.0f);
    std::vector<Reflection::GameError> errors = GameErrors::Take();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0].kind, GameErrorKind::Fault);
    EXPECT_EQ(errors[0].object.name, "Broken");
}

TEST_F(GameErrorFixture, CrashingDestructorDoesNotStopTheEditor)
{
    Level::Level level;
    LevelObject* object = AddFailing(level);
    FailurePlan::Get().Arm(FailureKind::NullPointer, GameCallback::Destructor);
    level.DestroyObject(object);
    EXPECT_EQ(level.GetObjectCount(), 0u);
    std::vector<Reflection::GameError> errors = GameErrors::Take();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0].callback, GameCallback::Destructor);
}

TEST_F(GameErrorFixture, FaultInAStepNamesTheInterruptedCall)
{
    auto level = std::make_unique<Level::Level>();
    LevelObject* object = AddFailing(*level);
    Core::Guid id = object->GetId();
    FailurePlan::Get().Arm(FailureKind::NullPointer, GameCallback::GameUpdate);
    GameErrors::SetSourceRoot(std::filesystem::path(__FILE__).parent_path());
    level->BeginPlay();
    std::optional<Core::Fault> fault = Core::FaultGuard::Run([&] { level->Update(0.016f); });
    ASSERT_TRUE(fault);
    Reflection::GameCall::ReportStepFault(*fault);
    GameErrors::SetSourceRoot({});
    std::vector<Reflection::GameError> errors = GameErrors::Take();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0].object.id, id);
    EXPECT_EQ(errors[0].callback, GameCallback::GameUpdate);
    EXPECT_NE(errors[0].file.find("GameErrorTestTypes.cpp"), std::string::npos) << errors[0].file;
    EXPECT_GT(errors[0].line, 0);
    Level::Level::Abandon(*level);
    static_cast<void>(level.release());
}

TEST_F(GameErrorFixture, AnExceptionNamesTheLineThatThrewIt)
{
    Level::Level level;
    AddFailing(level);
    FailurePlan::Get().Arm(FailureKind::StandardException, GameCallback::GameUpdate);
    GameErrors::SetSourceRoot(std::filesystem::path(__FILE__).parent_path());
    level.BeginPlay();
    level.Update(0.016f);
    GameErrors::SetSourceRoot({});
    std::vector<Reflection::GameError> errors = GameErrors::Take();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_NE(errors[0].file.find("GameErrorTestTypes.cpp"), std::string::npos) << errors[0].file;
    EXPECT_GT(errors[0].line, 0);
}

TEST_F(GameErrorFixture, RepeatedErrorsAreLoggedOnce)
{
    Level::Level level;
    LevelObject* object = AddFailing(level);
    FailurePlan::Get().Arm(FailureKind::StandardException, GameCallback::PropertiesChanged);
    for (int i = 0; i < 100; ++i)
    {
        Reflection::GameCall::Run(*object->GetComponent<FailingComponent>(), GameCallback::PropertiesChanged);
    }
    EXPECT_EQ(GameErrors::Take().size(), 1u);
}

TEST_F(GameErrorFixture, GuardedCallsStayCheap)
{
    constexpr int ObjectCount = 10000;
    constexpr int Frames = 60;
    Level::Level level;
    LevelObject* object = *level.CreateObject(LevelObject::StaticType());
    for (int i = 0; i < ObjectCount; ++i)
    {
        ASSERT_TRUE(object->AddComponent<Tests::RecordingComponent>());
    }
    level.BeginPlay();
    level.Update(0.001f);
    auto start = std::chrono::steady_clock::now();
    for (int frame = 0; frame < Frames; ++frame)
    {
        ASSERT_FALSE(Core::FaultGuard::Run([&] { level.Update(0.001f); }));
    }
    double milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / Frames;
    RecordProperty("MillisecondsPerFrame", std::to_string(milliseconds));
    std::printf("%.3f ms per frame for %d components\n", milliseconds, ObjectCount);
    EXPECT_LT(milliseconds, 4.0);
}
