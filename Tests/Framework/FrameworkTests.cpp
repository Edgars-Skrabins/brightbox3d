#include "Framework/Camera.h"
#include "Framework/FrameworkTestTypes.h"
#include "Framework/GameSession.h"
#include "Framework/LevelGameplaySettings.h"
#include "Level/ObjectReplacer.h"
#include "Serialization/ObjectSerializer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>

using namespace DeimosForge;
using namespace DeimosForge::Tests;
using Framework::GameplaySlot;
using Framework::LevelGameplaySettings;
using DeimosForge::Level::LevelObject;
using RuntimeLevel = DeimosForge::Level::Level;

namespace DeimosForge::Tests
{
    std::vector<std::string>& FrameworkLog()
    {
        static std::vector<std::string> log;
        return log;
    }
}

namespace
{
    void UseClasses(RuntimeLevel& level, const std::string& gameMode, const std::string& levelBehavior)
    {
        Serialization::JsonDocument& settings = level.GetSettings();
        LevelGameplaySettings::SetClassName(LevelGameplaySettings::GetOrCreateEntry(settings, GameplaySlot::GameMode), gameMode, settings.GetAllocator());
        LevelGameplaySettings::SetClassName(LevelGameplaySettings::GetOrCreateEntry(settings, GameplaySlot::LevelBehavior), levelBehavior, settings.GetAllocator());
    }

    std::vector<std::string> Filter(const std::string& suffix)
    {
        std::vector<std::string> result;
        std::copy_if(FrameworkLog().begin(), FrameworkLog().end(), std::back_inserter(result), [&](const std::string& entry) { return entry.size() >= suffix.size() && entry.compare(entry.size() - suffix.size(), suffix.size(), suffix) == 0; });
        return result;
    }
}

TEST(FrameworkTests, PossessUnpossessAndSwitchBodies)
{
    RuntimeLevel level;
    auto* controller = level.CreateEngineObject<Framework::PlayerController>();
    auto* first = *level.CreateObject<TestPlayable>();
    auto* second = *level.CreateObject<TestPlayable>();

    controller->Possess(*first);
    EXPECT_EQ(controller->GetPlayable(), first);
    EXPECT_EQ(first->GetController(), controller);
    EXPECT_EQ(first->m_possessions, 1);
    ASSERT_NE(controller->GetViewTarget(), nullptr);
    EXPECT_EQ(controller->GetViewTarget()->GetParent(), first);

    controller->UnPossess();
    EXPECT_EQ(controller->GetPlayable(), nullptr);
    EXPECT_EQ(first->GetController(), nullptr);
    EXPECT_EQ(first->m_unpossessions, 1);
    EXPECT_NE(controller->GetViewTarget(), nullptr);

    controller->Possess(*first);
    controller->Possess(*second);
    EXPECT_EQ(controller->GetPlayable(), second);
    EXPECT_EQ(first->GetController(), nullptr);
    EXPECT_EQ(second->GetController(), controller);
    EXPECT_EQ(first->m_unpossessions, 2);
}

TEST(FrameworkTests, ChangingTheViewTargetSwitchesTheActiveCamera)
{
    RuntimeLevel level;
    auto* controller = level.CreateEngineObject<Framework::PlayerController>();
    auto* authored = *level.CreateObject<Framework::Camera>();
    authored->SetPriority(5);
    auto* first = *level.CreateObject<Framework::Camera>();
    first->SetPriority(1);
    auto* second = *level.CreateObject<Framework::Camera>();
    EXPECT_EQ(Framework::Camera::FindActive(level), authored);

    controller->SetViewTarget(first);
    EXPECT_EQ(Framework::Camera::FindActive(level), first);
    controller->SetViewTarget(second);
    EXPECT_EQ(Framework::Camera::FindActive(level), second);
    EXPECT_EQ(first->GetPriority(), 1);
    controller->SetViewTarget(first);
    controller->SetViewTarget(first);
    EXPECT_EQ(Framework::Camera::FindActive(level), first);
    controller->SetViewTarget(nullptr);
    EXPECT_EQ(Framework::Camera::FindActive(level), authored);
    EXPECT_EQ(first->GetPriority(), 1);
}

TEST(FrameworkTests, DestroyedViewTargetIsForgotten)
{
    RuntimeLevel level;
    auto* controller = level.CreateEngineObject<Framework::PlayerController>();
    auto* camera = *level.CreateObject<Framework::Camera>();
    controller->SetViewTarget(camera);
    level.BeginPlay();
    level.Update(0.016f);
    EXPECT_EQ(controller->GetViewTarget(), camera);
    camera->Destroy();
    EXPECT_EQ(controller->GetViewTarget(), nullptr);
    level.Update(0.016f);
    level.Update(0.016f);
    EXPECT_EQ(controller->GetViewTarget(), nullptr);
    level.EndPlay();
}

TEST(FrameworkTests, DestroyedPlayableIsRespawnedByTheGameMode)
{
    RuntimeLevel level;
    UseClasses(level, "RecordingGameMode", "");
    auto* gameMode = static_cast<RecordingGameMode*>(Framework::GameSession::Start(level));
    ASSERT_NE(gameMode, nullptr);
    level.Update(0.016f);
    Framework::PlayerController* controller = gameMode->GetPlayerController(0);
    ASSERT_NE(controller, nullptr);
    Framework::PlayableLevelObject* original = controller->GetPlayable();
    ASSERT_NE(original, nullptr);
    EXPECT_EQ(gameMode->m_spawns, 1);

    original->Destroy();
    level.Update(0.016f);
    EXPECT_EQ(gameMode->m_spawns, 2);
    ASSERT_NE(controller->GetPlayable(), nullptr);
    EXPECT_NE(controller->GetPlayable(), original);
    EXPECT_EQ(controller->GetPlayable()->GetController(), controller);
    level.EndPlay();
}

TEST(FrameworkTests, APlayableDestroyedAsPlayEndsIsNotRespawned)
{
    RuntimeLevel level;
    UseClasses(level, "RecordingGameMode", "");
    auto* gameMode = static_cast<RecordingGameMode*>(Framework::GameSession::Start(level));
    level.Update(0.016f);
    Framework::PlayerController* controller = gameMode->GetPlayerController(0);
    controller->GetPlayable()->Destroy();
    level.EndPlay();
    EXPECT_EQ(gameMode->m_spawns, 1);
    EXPECT_EQ(controller->GetPlayable(), nullptr);
}

TEST(FrameworkTests, StartAndEndRunInSpecOrder)
{
    FrameworkLog().clear();
    RuntimeLevel level;
    UseClasses(level, "RecordingGameMode", "RecordingLevelBehavior");
    Framework::GameSession::Start(level);
    level.Update(0.016f);
    level.EndPlay();
    EXPECT_EQ(Filter(":Load"), (std::vector<std::string>{ "LevelBehavior:Load", "GameMode:Load", "GameState:Load" }));
    EXPECT_EQ(Filter(":Start"), (std::vector<std::string>{ "LevelBehavior:Start", "GameMode:Start", "GameState:Start" }));
    EXPECT_EQ(Filter(":End"), (std::vector<std::string>{ "GameState:End", "GameMode:End", "LevelBehavior:End" }));
}

TEST(FrameworkTests, NumberedObjectsGetTheSameIdsInEveryGame)
{
    std::vector<Core::Guid> ids[2];
    for (std::vector<Core::Guid>& spawned : ids)
    {
        RuntimeLevel level;
        UseClasses(level, "RecordingGameMode", "RecordingLevelBehavior");
        level.NumberNewObjects();
        Framework::GameSession::Start(level);
        level.ForEachObject([&](LevelObject& object) { spawned.push_back(object.GetId()); });
        spawned.push_back((*level.CreateObject<LevelObject>())->GetId());
        level.EndPlay();
    }
    EXPECT_GT(ids[0].size(), 1u);
    EXPECT_EQ(std::set<Core::Guid>(ids[0].begin(), ids[0].end()).size(), ids[0].size());
    EXPECT_EQ(ids[0], ids[1]);
}

TEST(FrameworkTests, HotReloadKeepsGameStateValuesAndPossession)
{
    RuntimeLevel level;
    UseClasses(level, "RecordingGameMode", "");
    Framework::GameModeBase* gameMode = Framework::GameSession::Start(level);
    level.Update(0.016f);
    static_cast<RecordingGameState*>(gameMode->GetGameState())->m_value = 42;
    Core::Guid playableId = gameMode->GetPlayerController(0)->GetPlayable()->GetId();
    auto* viewTarget = *level.CreateObject<Framework::Camera>();
    viewTarget->SetPriority(5);
    gameMode->GetPlayerController(0)->SetViewTarget(viewTarget);

    std::vector<const Reflection::TypeInfo*> replaced = { &RecordingGameState::StaticType(), &RecordingGameMode::StaticType(), &TestPlayable::StaticType(), &Framework::PlayerController::StaticType() };
    DeimosForge::Level::ReplacementBatch batch;
    DeimosForge::Level::ObjectReplacer::Extract(level, [&](const Reflection::TypeInfo& type) { return std::find(replaced.begin(), replaced.end(), &type) != replaced.end(); }, batch);
    DeimosForge::Level::ObjectReplacer::DestroyExtracted(batch);
    DeimosForge::Level::ObjectReplacer::Restore(batch);

    Framework::GameModeBase* reloaded = Framework::GameModeBase::Get(level);
    ASSERT_NE(reloaded, nullptr);
    auto* state = Reflection::Cast<RecordingGameState>(reloaded->GetGameState());
    ASSERT_NE(state, nullptr);
    EXPECT_EQ(state->m_value, 42);
    EXPECT_EQ(state->GetGameMode(), reloaded);
    Framework::PlayerController* controller = reloaded->GetPlayerController(0);
    ASSERT_NE(controller, nullptr);
    ASSERT_NE(controller->GetPlayable(), nullptr);
    EXPECT_EQ(controller->GetPlayable()->GetId(), playableId);
    EXPECT_EQ(controller->GetPlayable()->GetController(), controller);
    EXPECT_EQ(controller->GetPlayable(), level.FindObject(playableId));
    EXPECT_EQ(controller->GetViewTarget(), viewTarget);
    controller->SetViewTarget(nullptr);
    EXPECT_EQ(viewTarget->GetPriority(), 5);
    level.Update(0.016f);
    level.EndPlay();
}

TEST(FrameworkTests, CameraAntiAliasingLoadsByNameIntoTheRenderView)
{
    RuntimeLevel level("Camera");
    auto* camera = *level.CreateObject<Framework::Camera>();
    const Reflection::PropertyInfo* property = Framework::Camera::StaticType().FindProperty("m_antiAliasing");
    ASSERT_NE(property, nullptr);
    ASSERT_NE(property->value.enumInfo, nullptr);
    EXPECT_NE(property->value.enumInfo->FindByName("SMAA"), nullptr);

    Serialization::JsonDocument document;
    document.Parse(R"({ "m_antiAliasing": "SMAA" })");
    Serialization::DeserializeProperties(*camera, document);
    EXPECT_EQ(camera->BuildRenderView(64, 64, 1).post.antiAliasing, Rendering::AntiAliasing::SMAA);
}

TEST(FrameworkTests, CameraLocalShadowSettingsReachTheRenderView)
{
    RuntimeLevel level("Camera");
    auto* camera = *level.CreateObject<Framework::Camera>();
    Rendering::ShadowSettings defaults = camera->BuildRenderView(64, 64, 1).shadows;
    EXPECT_TRUE(defaults.localEnabled);
    EXPECT_EQ(defaults.localAtlasSize, Rendering::LocalShadowAtlasSize::Size8192);
    EXPECT_FLOAT_EQ(defaults.localDistance, 40.0f);

    Serialization::JsonDocument document;
    document.Parse(R"({ "m_localShadows": false, "m_localShadowAtlasSize": "Size4096", "m_localShadowDistance": 25.0 })");
    Serialization::DeserializeProperties(*camera, document);
    Rendering::ShadowSettings loaded = camera->BuildRenderView(64, 64, 1).shadows;
    EXPECT_FALSE(loaded.localEnabled);
    EXPECT_EQ(loaded.localAtlasSize, Rendering::LocalShadowAtlasSize::Size4096);
    EXPECT_FLOAT_EQ(loaded.localDistance, 25.0f);
}

TEST(FrameworkTests, AMovedEngineObjectLivesOnInTheOtherLevel)
{
    FrameworkLog().clear();
    auto first = std::make_unique<RuntimeLevel>();
    auto* state = first->CreateEngineObject<RecordingGameState>();
    first->BeginPlay();
    first->Update(0.016f);
    state->m_value = 7;

    RuntimeLevel second;
    first->MoveEngineObject(*state, second);
    first->EndPlay();
    first.reset();
    EXPECT_EQ(state->GetLevel(), &second);
    EXPECT_EQ(second.FindEngineObjectOfType<RecordingGameState>(), state);
    second.BeginPlay();
    second.Update(0.016f);
    second.Update(0.016f);
    EXPECT_EQ(state->m_value, 7);
    EXPECT_EQ(state->m_updates, 3);
    EXPECT_EQ(FrameworkLog(), (std::vector<std::string>{ "GameState:Load", "GameState:Start" }));
    second.EndPlay();
    EXPECT_EQ(FrameworkLog().back(), "GameState:End");
}
