#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Profiler.h"
#include "EditorContext.h"
#include "Framework/Game.h"
#include "Framework/LevelGameplaySettings.h"
#include "HotReload.h"
#include "Level/GameErrorTestTypes.h"
#include "Level/LevelSerializer.h"
#include "PlaySession.h"
#include "Reflection/GameErrors.h"
#include "Reflection/TypeRegistry.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

using namespace DeimosForge;
using Level::LevelObject;
using Reflection::GameCallback;
using Tests::FailingComponent;
using Tests::FailurePlan;
using Tests::FailureKind;

namespace
{
    const std::string CulpritHeader = R"(#pragma once

#include "Level/LevelObject.h"

DeimosClass()
class Culprit : public DeimosForge::Level::LevelObjectComponent
{
    DeimosBody()
public:
    void OnGameUpdate(float deltaTime) override;
};
)";
    const std::string CulpritSource = R"(#include "Culprit.h"

#include "Core/Debug.h"

#include <stdexcept>

int* volatile s_missing = nullptr;
)";
    const std::string CrashingUpdate = "void Culprit::OnGameUpdate(float deltaTime) { *s_missing = 1; }\n";
    const std::string WorkingUpdate = "void Culprit::OnGameUpdate(float deltaTime) { DeimosForge::Debug::Log(\"working again\"); }\n";
    const std::string ThrowingUpdate = "void Culprit::OnGameUpdate(float deltaTime) { throw std::runtime_error(\"thrown by a script\"); }\n";
    const std::string CrashingStatic = WorkingUpdate + "int StartBadly() { *s_missing = 1; return 1; }\nint s_bad = StartBadly();\n";

    class IsolationFixture : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            FailurePlan::Get().Reset();
            m_root = Tests::MakeTempDirectory("Isolation");
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(m_root, "Isolation")));
            ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
            LevelObject* object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Broken");
            ASSERT_TRUE(object->AddComponent<FailingComponent>());
            m_broken = object->GetId();
            m_context.GetSelectionService().ClearSelection();
            m_context.GetLevelService().SetPlaySession(&m_session);
        }

        void TearDown() override
        {
            FailurePlan::Get().Reset();
            m_session.Stop();
            m_context.GetLevelService().SetPlaySession(nullptr);
            m_context.GetProjectService().CloseProject();
            Reflection::GameErrors::Take();
            std::error_code ignored;
            std::filesystem::remove_all(m_root, ignored);
        }

        std::string EditedLevel()
        {
            Serialization::JsonDocument document;
            Level::LevelSerializer::WriteCollection(*m_context.GetLevelService().GetEditLevel()->GetDefaultCollection(), document, document.GetAllocator());
            return Serialization::WriteJson(document, Serialization::JsonFormat::Compact);
        }

        bool CompileScript(Editor::HotReload& reload, const std::string& update)
        {
            std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
            EXPECT_TRUE(Core::FileSystem::WriteText(scripts / "Culprit.h", CulpritHeader));
            EXPECT_TRUE(Core::FileSystem::WriteText(scripts / "Culprit.cpp", CulpritSource + update));
            Core::Log::Clear();
            reload.RequestCompile();
            do
            {
                reload.Update();
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            } while (reload.IsCompiling());
            return reload.GetState() == Editor::CompileState::Succeeded;
        }

        static bool LogMentions(const std::string& text)
        {
            bool found = false;
            Core::Log::ForEach([&](const Core::LogEntry& entry) { found |= (entry.message + entry.file).find(text) != std::string::npos; });
            return found;
        }

        std::filesystem::path RecoveryFile() const { return m_root / "Cache" / "Recovery" / "Recovery.json"; }

        std::filesystem::path m_root;
        Editor::EditorContext m_context;
        Editor::PlaySession m_session{ m_context };
        Core::Guid m_broken;
    };

    const std::string PurseHeader = R"(#pragma once

#include "Framework/GameData.h"

DeimosClass()
class Purse : public DeimosForge::Framework::GameData
{
    DeimosBody()
public:
    DeimosProperty()
    int m_coins = 0;
};
)";

    class SwitchFaultTests : public IsolationFixture, public ::testing::WithParamInterface<GameCallback>
    {
    };

    class PlayModeFaultTests : public IsolationFixture, public ::testing::WithParamInterface<std::tuple<FailureKind, GameCallback>>
    {
    };
}

TEST_F(IsolationFixture, ExceptionPausesSelectsAndCanBeResumed)
{
    std::string before = EditedLevel();
    FailurePlan::Get().Arm(FailureKind::StandardException, GameCallback::GameUpdate);
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.016f);
    EXPECT_TRUE(m_session.IsActive());
    EXPECT_TRUE(m_session.IsPaused());
    EXPECT_FALSE(m_session.GetInterruption().empty());
    ASSERT_EQ(m_context.GetSelectionService().GetSelection().size(), 1u);
    EXPECT_EQ(m_context.GetSelectionService().GetSelection()[0], m_broken);
    m_session.SetPaused(false);
    EXPECT_TRUE(m_session.GetInterruption().empty());
    float time = m_session.GetLevel()->GetTime();
    m_session.Tick(0.016f);
    EXPECT_FALSE(m_session.IsPaused());
    EXPECT_GT(m_session.GetLevel()->GetTime(), time);
    m_session.Stop();
    EXPECT_FALSE(m_session.IsActive());
    EXPECT_EQ(EditedLevel(), before);
}

TEST_P(PlayModeFaultTests, StopsPlayModeAndLeavesTheEditorUsable)
{
    auto [kind, callback] = GetParam();
    std::string before = EditedLevel();
    size_t levels = Level::Level::GetAllLevels().size();
    FailurePlan::Get().Arm(kind, callback);
    if (m_session.Start())
    {
        m_session.Tick(0.05f);
        m_session.Stop();
    }
    EXPECT_FALSE(m_session.IsActive());
    EXPECT_FALSE(m_session.GetInterruption().empty());
    EXPECT_EQ(EditedLevel(), before);
    EXPECT_LE(Level::Level::GetAllLevels().size(), levels);
    FailurePlan::Get().Reset();
    EXPECT_TRUE(m_context.GetLevelService().SaveLevel());
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.05f);
    EXPECT_TRUE(m_session.IsActive());
    EXPECT_FALSE(m_session.IsPaused());
}

INSTANTIATE_TEST_SUITE_P(EveryStep, PlayModeFaultTests, ::testing::Combine(
    ::testing::Values(FailureKind::NullPointer, FailureKind::Assertion, FailureKind::StackOverflow, FailureKind::Terminate),
    ::testing::Values(GameCallback::Constructor, GameCallback::PropertiesChanged, GameCallback::GameLoad, GameCallback::GameStart, GameCallback::GameUpdate, GameCallback::GameEnd, GameCallback::Destructor)));

TEST_F(IsolationFixture, AFaultInsideAScopeLeavesTheNextFramesTreeCorrect)
{
    std::vector<Core::ProfileFrame> frames;
    Core::ProfileRecorder recorder([&](const Core::ProfileFrame& frame) { frames.push_back(frame); });
    FailurePlan::Get().Arm(FailureKind::NullPointer, GameCallback::GameUpdate);
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.016f);
    ASSERT_FALSE(m_session.IsActive());
    FailurePlan::Get().Reset();
    Core::Profiler::EndFrame();

    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.016f);
    Core::Profiler::EndFrame();
    ASSERT_EQ(frames.size(), 2u);
    auto find = [](const std::vector<Core::ProfileNode>& nodes, const std::string& name) { return std::ranges::find(nodes, name, &Core::ProfileNode::name); };
    const std::vector<Core::ProfileNode>& roots = frames[1].nodes;
    auto update = find(roots, "Level.Update");
    ASSERT_NE(update, roots.end());
    EXPECT_EQ(update->calls, 1);
    auto updates = find(update->children, "Updates");
    ASSERT_NE(updates, update->children.end());
    auto component = find(updates->children, "FailingComponent");
    ASSERT_NE(component, updates->children.end());
    EXPECT_EQ(component->calls, 1);
}

TEST_P(SwitchFaultTests, StopsPlayModeAndLeavesTheEditorUsable)
{
    ASSERT_TRUE(m_context.GetLevelService().SaveLevel());
    std::string before = EditedLevel();
    size_t levels = Level::Level::GetAllLevels().size();
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.05f);
    Framework::Game::OpenLevel(Assets::AssetReference<Level::LevelAsset>(m_context.GetLevelService().GetEditLevel()->GetAsset()));
    FailurePlan::Get().Arm(FailureKind::NullPointer, GetParam());
    m_session.Tick(0.05f);
    EXPECT_FALSE(m_session.IsActive());
    EXPECT_EQ(EditedLevel(), before);
    EXPECT_LE(Level::Level::GetAllLevels().size(), levels);
    FailurePlan::Get().Reset();
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.05f);
    EXPECT_FALSE(m_session.IsPaused());
}

INSTANTIATE_TEST_SUITE_P(EveryStep, SwitchFaultTests, ::testing::Values(GameCallback::Constructor, GameCallback::GameEnd, GameCallback::Destructor, GameCallback::GameLoad));

TEST_F(IsolationFixture, VariantEditsReachPlacedCopiesAfterAFault)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*level->FindObject(m_broken), "");
    FailurePlan::Get().Arm(FailureKind::NullPointer, GameCallback::GameUpdate);
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.05f);
    ASSERT_FALSE(m_session.IsActive());
    FailurePlan::Get().Reset();

    Level::Level editing;
    LevelObject* root = *Level::LevelSerializer::OpenAsset(editing, nullptr, variant);
    root->GetComponent<FailingComponent>()->m_value = 9.0f;
    ASSERT_TRUE(Level::LevelSerializer::SaveAsset(*root, variant));
    LevelObject* placed = level->FindObject(m_broken);
    EXPECT_FLOAT_EQ(placed->GetComponent<FailingComponent>()->m_value, 9.0f);
    EXPECT_TRUE(Level::LevelSerializer::ComputeOverrides(*placed).empty());
}

TEST_F(IsolationFixture, AVariantThatFaultsWhenItLoadsLeavesTheEditorUsable)
{
    ASSERT_TRUE(m_context.GetAssetCreationService().CreateVariantAsset(*m_context.GetLevelService().GetEditLevel()->FindObject(m_broken), "").IsValid());
    std::string before = EditedLevel();
    size_t levels = Level::Level::GetAllLevels().size();
    FailurePlan::Get().Arm(FailureKind::NullPointer, GameCallback::Constructor);
    EXPECT_FALSE(m_session.Start());
    EXPECT_LE(Level::Level::GetAllLevels().size(), levels);
    FailurePlan::Get().Reset();
    EXPECT_EQ(EditedLevel(), before);
    EXPECT_TRUE(m_session.Start());
}

TEST_F(IsolationFixture, FailingGameModeFallsBackAndPauses)
{
    Serialization::JsonDocument& settings = m_context.GetLevelService().GetEditLevel()->GetSettings();
    Serialization::JsonValue& entry = Framework::LevelGameplaySettings::GetOrCreateEntry(settings, Framework::GameplaySlot::GameMode);
    Framework::LevelGameplaySettings::SetClassName(entry, "FailingGameMode", settings.GetAllocator());
    FailurePlan::Get().Arm(FailureKind::StandardException, GameCallback::GameModeSetup);
    ASSERT_TRUE(m_session.Start());
    EXPECT_TRUE(m_session.IsPaused());
    EXPECT_NE(m_session.GetInterruption().find("FailingGameMode"), std::string::npos);
}

TEST_F(IsolationFixture, UnsavedChangesSurviveAKilledEditor)
{
    std::string before = EditedLevel();
    ASSERT_TRUE(m_session.Start());
    ASSERT_TRUE(std::filesystem::exists(RecoveryFile()));
    std::filesystem::path kept = m_root / "Kept.json";
    std::filesystem::copy_file(RecoveryFile(), kept);
    m_session.Stop();
    m_context.GetProjectService().CloseProject();
    EXPECT_FALSE(std::filesystem::exists(RecoveryFile()));

    std::filesystem::copy_file(kept, RecoveryFile());
    ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
    EXPECT_TRUE(m_context.GetRecoveryService().IsPending());
    EXPECT_NE(EditedLevel(), before);
    ASSERT_TRUE(Tests::Succeeded(m_context.GetRecoveryService().Restore()));
    EXPECT_EQ(EditedLevel(), before);
    EXPECT_TRUE(m_context.GetLevelService().IsDirty());
    EXPECT_TRUE(std::filesystem::exists(RecoveryFile()));
    EXPECT_TRUE(m_context.GetLevelService().SaveLevel());
    EXPECT_FALSE(std::filesystem::exists(RecoveryFile()));
}

TEST_F(IsolationFixture, UnsavedChangesAreWrittenRegularly)
{
    Editor::RecoveryService& recovery = m_context.GetRecoveryService();
    recovery.Update(Editor::RecoveryService::WriteInterval * 0.5f);
    EXPECT_FALSE(std::filesystem::exists(RecoveryFile()));
    recovery.Update(Editor::RecoveryService::WriteInterval * 0.5f);
    EXPECT_TRUE(std::filesystem::exists(RecoveryFile()));
}

TEST_F(IsolationFixture, KeptRecoveryIsOfferedInTheNextSession)
{
    std::string before = EditedLevel();
    m_context.GetRecoveryService().KeepForNextSession();
    m_context.GetProjectService().CloseProject();
    ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
    ASSERT_TRUE(m_context.GetRecoveryService().IsPending());
    ASSERT_TRUE(Tests::Succeeded(m_context.GetRecoveryService().Restore()));
    EXPECT_EQ(EditedLevel(), before);
}

TEST_F(IsolationFixture, DiscardedRecoveryIsGone)
{
    m_context.GetRecoveryService().Write();
    std::filesystem::path kept = m_root / "Kept.json";
    std::filesystem::copy_file(RecoveryFile(), kept);
    m_context.GetProjectService().CloseProject();
    std::filesystem::copy_file(kept, RecoveryFile());
    ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
    m_context.GetRecoveryService().Write();
    EXPECT_TRUE(m_context.GetRecoveryService().IsPending());
    m_context.GetRecoveryService().Discard();
    EXPECT_FALSE(m_context.GetRecoveryService().IsPending());
    EXPECT_FALSE(std::filesystem::exists(RecoveryFile()));
}

TEST_F(IsolationFixture, CrashingScriptIsFixedAndPlayedInTheSameSession)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    Editor::HotReload reload(m_context);
    ASSERT_TRUE(CompileScript(reload, CrashingUpdate)) << reload.GetStatusText();
    LevelObject* object = m_context.GetLevelService().GetEditLevel()->FindObject(m_broken);
    ASSERT_TRUE(object->AddComponent(*Reflection::TypeRegistry::Find("Culprit")));
    Reflection::GameErrors::Take();

    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.016f);
    EXPECT_FALSE(m_session.IsActive());
    EXPECT_TRUE(LogMentions("Culprit::OnGameUpdate"));
    EXPECT_TRUE(LogMentions("Culprit.cpp")) << "the source line is reported";

    ASSERT_TRUE(CompileScript(reload, WorkingUpdate)) << reload.GetStatusText();
    object = m_context.GetLevelService().GetEditLevel()->FindObject(m_broken);
    ASSERT_EQ(object->GetComponents().size(), 2u);
    EXPECT_EQ(object->GetComponents()[1]->GetType().GetName(), "Culprit");
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.016f);
    EXPECT_TRUE(m_session.IsActive());
    EXPECT_FALSE(m_session.IsPaused());
    EXPECT_TRUE(LogMentions("working again"));

    ASSERT_TRUE(CompileScript(reload, ThrowingUpdate)) << reload.GetStatusText();
    m_session.Tick(0.016f);
    EXPECT_TRUE(m_session.IsPaused());
    ASSERT_TRUE(CompileScript(reload, WorkingUpdate)) << reload.GetStatusText();
    Core::Log::Clear();
    m_session.SetPaused(false);
    m_session.Tick(0.016f);
    EXPECT_FALSE(m_session.IsPaused());
    EXPECT_TRUE(LogMentions("working again")) << "a fixed script runs again without restarting PlayMode";
    m_session.Stop();

    EXPECT_FALSE(CompileScript(reload, CrashingStatic));
    EXPECT_NE(Reflection::TypeRegistry::Find("Culprit"), nullptr);
    ASSERT_TRUE(CompileScript(reload, WorkingUpdate)) << reload.GetStatusText();
    ASSERT_TRUE(m_session.Start());
    m_session.Tick(0.016f);
    EXPECT_TRUE(m_session.IsActive());
    m_session.Stop();
    reload.OnProjectClosed();
}

TEST_F(IsolationFixture, GameDataSurvivesAReloadAfterASwitch)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    ASSERT_TRUE(Core::FileSystem::WriteText(m_context.GetProjectService().GetProject().GetScriptsDirectory() / "Purse.h", PurseHeader));
    Editor::HotReload reload(m_context);
    ASSERT_TRUE(CompileScript(reload, ThrowingUpdate)) << reload.GetStatusText();
    ASSERT_TRUE(m_context.GetLevelService().SaveLevel());
    auto coins = [&]() -> int&
    {
        const Reflection::TypeInfo& type = *Reflection::TypeRegistry::Find("Purse");
        return type.FindProperty("m_coins")->GetValue<int>(Framework::GameData::GetOrCreate(*m_session.GetLevel(), type));
    };

    ASSERT_TRUE(m_session.Start());
    coins() = 7;
    Framework::Game::OpenLevel(Assets::AssetReference<Level::LevelAsset>(m_context.GetLevelService().GetEditLevel()->GetAsset()));
    m_session.Tick(0.016f);
    EXPECT_EQ(m_session.GetLevel()->GetFrameCount(), 0u);
    EXPECT_EQ(coins(), 7);
    ASSERT_TRUE(CompileScript(reload, WorkingUpdate)) << reload.GetStatusText();
    m_session.Tick(0.016f);
    EXPECT_TRUE(m_session.IsActive());
    EXPECT_EQ(coins(), 7);
    m_session.Stop();
    reload.OnProjectClosed();
}

TEST_F(IsolationFixture, SavedLevelNeedsNoRecovery)
{
    ASSERT_TRUE(m_context.GetLevelService().SaveLevel());
    ASSERT_TRUE(m_session.Start());
    EXPECT_FALSE(std::filesystem::exists(RecoveryFile()));
}
