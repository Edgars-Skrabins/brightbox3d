#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Editor/ProjectFixture.h"
#include "Framework/FrameworkTestTypes.h"
#include "Framework/GameHost.h"
#include "Framework/GameHostTestTypes.h"
#include "Framework/LevelGameplaySettings.h"
#include "Framework/SaveTestTypes.h"
#include "Level/LevelSerializer.h"

#include <algorithm>

using namespace DeimosForge;
using namespace DeimosForge::Tests;
using Framework::Game;
using Framework::GameHost;
using Framework::GameplaySlot;
using Framework::WindowSettings;

namespace
{
    constexpr float FrameTime = 1.0f / 60.0f;
    using LevelReference = Assets::AssetReference<Level::LevelAsset>;

    class GameHostTests : public ProjectFixture
    {
    protected:
        void TearDown() override
        {
            m_host.Stop();
            ProjectFixture::TearDown();
        }

        LevelReference CreateLevel(const std::string& name, GameplaySlot slot = GameplaySlot::GameMode, const std::string& className = "GameModeBase")
        {
            Editor::LevelService& levels = m_context.GetLevelService();
            EXPECT_TRUE(levels.NewLevel("Levels/" + name + ".level"));
            Level::Level& level = *levels.GetEditLevel();
            Serialization::JsonDocument& settings = level.GetSettings();
            Framework::LevelGameplaySettings::SetClassName(Framework::LevelGameplaySettings::GetOrCreateEntry(settings, slot), className, settings.GetAllocator());
            level.GetDefaultCollection()->SetDirty(true);
            EXPECT_TRUE(levels.SaveLevel());
            return LevelReference(level.GetAsset());
        }

        void Start(const LevelReference& level)
        {
            m_host.Start(std::move(*Level::LevelSerializer::LoadLevel(level.guid)));
        }

        Core::Guid PlayedLevel() const { return m_host.GetLevel()->GetAsset(); }

        GameHost m_host{ { .saveDirectory = MakeTempDirectory("HostSaves"), .objectIds = Framework::ObjectIds::Numbered } };
    };
}

TEST_F(GameHostTests, TheLastRequestedLevelOpensAfterTheUpdate)
{
    LevelReference first = CreateLevel("First");
    LevelReference second = CreateLevel("Second");
    LevelReference third = CreateLevel("Third");
    Start(first);
    m_host.GetLevel()->SetFixedDeltaTime(0.05f);
    int updates = 0;
    m_host.GetLevel()->GetTimers().After(*m_host.GetLevel()->FindEngineObjectOfType<Framework::GameModeBase>(), 0.0f, [&]
    {
        Game::OpenLevel(second);
        Game::OpenLevel(third);
        EXPECT_EQ(PlayedLevel(), first.guid);
        ++updates;
    });
    m_host.Update(FrameTime);
    EXPECT_EQ(updates, 1);
    EXPECT_EQ(PlayedLevel(), third.guid);
    EXPECT_FLOAT_EQ(m_host.GetLevel()->GetFixedDeltaTime(), 0.05f);
    m_host.Update(FrameTime);
    EXPECT_EQ(PlayedLevel(), third.guid);
}

TEST_F(GameHostTests, TheOldLevelEndsAndTheNewOneGetsItsOwnGameMode)
{
    LevelReference first = CreateLevel("First", GameplaySlot::GameMode, "RecordingGameMode");
    LevelReference second = CreateLevel("Second");
    FrameworkLog().clear();
    Start(first);
    m_host.Update(FrameTime);
    std::vector<Core::Guid> events;
    m_host.OnLevelClosing.Subscribe([&](Level::Level& level) { events.push_back(level.GetAsset()); });
    m_host.OnLevelOpened.Subscribe([&](Level::Level& level) { events.push_back(level.GetAsset()); });
    EXPECT_EQ(std::ranges::count(FrameworkLog(), "GameMode:End"), 0);
    Game::OpenLevel(second);
    m_host.Update(FrameTime);
    EXPECT_EQ(std::ranges::count(FrameworkLog(), "GameMode:End"), 1);
    EXPECT_EQ(events, (std::vector<Core::Guid>{ first.guid, second.guid }));
    EXPECT_EQ(m_host.GetLevel()->FindEngineObjectOfType<RecordingGameMode>(), nullptr);
    EXPECT_NE(m_host.GetLevel()->FindEngineObjectOfType<Framework::GameModeBase>(), nullptr);
    m_host.Stop();
    EXPECT_EQ(events.back(), second.guid);
    EXPECT_EQ(events.size(), 3u);
}

TEST_F(GameHostTests, AMissingLevelLeavesTheGameInTheOldOne)
{
    Start(CreateLevel("First"));
    Level::Level* level = m_host.GetLevel();
    uint64_t errors = Core::Log::TotalErrors();
    Game::OpenLevel(LevelReference(Core::Guid::Generate()));
    m_host.Update(FrameTime);
    EXPECT_EQ(Core::Log::TotalErrors(), errors + 1);
    EXPECT_EQ(m_host.GetLevel(), level);
    m_host.Update(FrameTime);
    EXPECT_EQ(Core::Log::TotalErrors(), errors + 1);
    EXPECT_EQ(level->GetFrameCount(), 2u);
}

TEST_F(GameHostTests, OpeningTheSameLevelRestartsIt)
{
    LevelReference first = CreateLevel("First");
    Start(first);
    Core::Guid spawned = (*m_host.GetLevel()->CreateObject(Level::LevelObject::StaticType()))->GetId();
    Game::OpenLevel(first);
    m_host.Update(FrameTime);
    EXPECT_EQ(PlayedLevel(), first.guid);
    EXPECT_EQ(m_host.GetLevel()->GetFrameCount(), 0u);
    EXPECT_EQ(m_host.GetLevel()->FindObject(spawned), nullptr);
    EXPECT_EQ((*m_host.GetLevel()->CreateObject(Level::LevelObject::StaticType()))->GetId(), spawned) << "new objects are numbered from the start again";
}

TEST_F(GameHostTests, ALevelCanOpenAnotherWhenItStarts)
{
    OpeningBehavior::s_next = CreateLevel("Second");
    Start(CreateLevel("First", GameplaySlot::LevelBehavior, "OpeningBehavior"));
    m_host.Update(FrameTime);
    EXPECT_EQ(PlayedLevel(), OpeningBehavior::s_next.guid);
}

TEST_F(GameHostTests, GameDataOutlivesTheLevelAndCanBeSavedWhenItEnds)
{
    LevelReference second = CreateLevel("Second");
    Start(CreateLevel("First", GameplaySlot::LevelBehavior, "SavingBehavior"));
    HeroProgress* progress = Game::GetData<HeroProgress>();
    ASSERT_NE(progress, nullptr);
    EXPECT_EQ(Game::GetData<HeroProgress>(), progress);
    progress->m_coins = 5;
    SavingBehavior::s_saved = false;
    Game::OpenLevel(second);
    m_host.Update(FrameTime);
    EXPECT_EQ(Game::GetData<HeroProgress>(), progress);
    EXPECT_EQ(progress->GetLevel(), m_host.GetLevel());
    EXPECT_TRUE(SavingBehavior::s_saved);
    progress->m_coins = 0;
    ASSERT_TRUE(Succeeded(Game::Load("end")));
    EXPECT_EQ(progress->m_coins, 5);
    ASSERT_EQ(Game::GetSaves().size(), 1u);
    ASSERT_TRUE(Succeeded(Game::DeleteSave("end")));
    EXPECT_TRUE(Game::GetSaves().empty());
}

TEST_F(GameHostTests, ARunningGameTestGoesOnInTheNewLevel)
{
    LevelReference second = CreateLevel("Second");
    std::unique_ptr<Level::Level> level = std::move(*Level::LevelSerializer::LoadLevel(CreateLevel("First").guid));
    auto* test = level->CreateEngineObject<CountingTest>();
    m_host.Start(std::move(level));
    Game::OpenLevel(second);
    m_host.Update(FrameTime);
    m_host.Update(FrameTime);
    EXPECT_EQ(test->GetLevel(), m_host.GetLevel());
    EXPECT_EQ(test->m_starts, 1);
    EXPECT_EQ(test->m_updates, 2);
}

TEST_F(GameHostTests, WindowChangesAreLimitedAndAnnounced)
{
    Start(CreateLevel("First"));
    std::vector<WindowSettings> changes;
    m_host.OnWindowSettingsChanged.Subscribe([&](const WindowSettings& before, const WindowSettings& now)
    {
        changes.push_back(before);
        changes.push_back(now);
    });
    Game::SetWindowSize(10, 100000);
    ASSERT_EQ(changes.size(), 2u);
    EXPECT_EQ(changes[0].width, 1280);
    EXPECT_EQ(changes[1].width, WindowSettings::MinWidth);
    EXPECT_EQ(changes[1].height, WindowSettings::MaxHeight);
    Game::SetVSync(Framework::VSync::Off);
    Game::SetWindowMode(Framework::WindowMode::Fullscreen);
    EXPECT_FALSE(Game::GetWindowSettings().vSync);
    EXPECT_EQ(Game::GetWindowSettings().mode, Framework::WindowMode::Fullscreen);
    EXPECT_EQ(Game::GetWindowSettings().width, WindowSettings::MinWidth);
}

TEST_F(GameHostTests, WithoutAGameNothingHappens)
{
    LevelReference first = CreateLevel("First");
    Start(first);
    Game::Quit();
    EXPECT_TRUE(Game::IsQuitRequested());
    m_host.Stop();
    uint64_t errors = Core::Log::TotalErrors();
    Game::OpenLevel(first);
    Game::SetWindowSize(800, 600);
    EXPECT_EQ(Game::GetData<HeroProgress>(), nullptr);
    EXPECT_FALSE(Game::IsQuitRequested());
    EXPECT_EQ(Game::Save("slot").GetError().GetId(), Core::EngineText::NoGameRunning);
    EXPECT_EQ(Core::Log::TotalErrors(), errors);
    EXPECT_EQ(m_host.GetWindowSettings().width, 1280);
}
