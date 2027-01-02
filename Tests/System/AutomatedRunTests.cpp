#include "Common/TestUtilities.h"
#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Core/StringUtils.h"
#include "Core/Version.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Framework/LevelGameplaySettings.h"
#include "Level/MissingComponent.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/ProfileReportSchema.h"
#include "Runtime/ProjectUpgrade.h"
#include "Runtime/RunReportSchema.h"
#include "Serialization/Json.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <format>
#include <map>
#include <string>
#include <vector>

using namespace DeimosForge;
namespace ProfileSchema = Runtime::ProfileReportSchema;
namespace Schema = Runtime::RunReportSchema;

namespace
{
    constexpr const char* ProjectName = "RunGame";
    constexpr const char* CrashVariable = "DEIMOS_TEST_CRASH";
    constexpr const char* MainLevel = "Main";
    constexpr const char* ScriptComponent = "Patrol";

    constexpr const char* GameModeHeader = R"(#pragma once
#include "Framework/GameModeBase.h"

DeimosClass()
class @ : public DeimosForge::Framework::GameModeBase
{
    DeimosBody()
public:
    void OnGameUpdate(float deltaTime) override;
    void OnGameEnd() override;
};
)";

    constexpr const char* ComponentHeader = R"(#pragma once
#include "Level/LevelObject.h"

DeimosClass()
class @ : public DeimosForge::Level::LevelObjectComponent
{
    DeimosBody()
};
)";

    constexpr const char* GameTestHeader = R"(#pragma once
#include "Framework/GameTest.h"

DeimosClass()
class @ : public DeimosForge::Framework::GameTest
{
    DeimosBody()
public:
    std::string GetLevelPath() const override { return "Levels/Marker.level"; }
    float GetTimeLimit() const override { return 0.5f; }
    void OnGameUpdate(float deltaTime) override;
};
)";

    constexpr const char* ThrowingMode = R"(#include "ThrowingMode.h"
#include <stdexcept>
void ThrowingMode::OnGameEnd() {}
void ThrowingMode::OnGameUpdate(float)
{
    throw std::runtime_error("thrown on purpose");
}
)";
    constexpr int ThrowingLine = 6;

    constexpr const char* CrashingMode = R"(#include "CrashingMode.h"
void CrashingMode::OnGameEnd() {}
void CrashingMode::OnGameUpdate(float)
{
    int* volatile nothing = nullptr;
    *nothing = 1;
}
)";

    constexpr const char* WalkingMode = R"(#include "WalkingMode.h"
#include "Core/Debug.h"
#include "Framework/PlayerController.h"
#include "Level/Level.h"
#include "Level/LevelObject.h"
void WalkingMode::OnGameUpdate(float deltaTime)
{
    if (GetPlayerController(0)->IsKeyDown(DeimosForge::Platform::Key::D))
    {
        GetLevel()->FindObjectByName("Marker")->GetTransform().Translate({ 3.0f * deltaTime, 0.0f, 0.0f });
    }
}
void WalkingMode::OnGameEnd()
{
    DeimosForge::Debug::Log("walked " + std::to_string(GetLevel()->FindObjectByName("Marker")->GetTransform().GetPosition().x));
}
)";

    constexpr const char* RunnerHeader = R"(#pragma once
#include "Level/LevelObject.h"

DeimosClass()
class @ : public DeimosForge::Level::LevelObjectComponent
{
    DeimosBody()
public:
    void OnGameUpdate(float deltaTime) override;
};
)";

    constexpr const char* Runner = R"(#include "Runner.h"
void Runner::OnGameUpdate(float) {}
)";

    constexpr const char* RunningMode = R"(#include "RunningMode.h"
#include "Level/Level.h"
#include "Runner.h"
void RunningMode::OnGameEnd() {}
void RunningMode::OnGameUpdate(float)
{
    DeimosForge::Level::LevelObject* marker = GetLevel()->FindObjectByName("Marker");
    if (!marker->GetComponent<Runner>())
    {
        (void)marker->AddComponent<Runner>();
    }
}
)";

    constexpr const char* SavingMode = R"(#include "SavingMode.h"
#include "Core/Debug.h"
#include "Framework/Game.h"
using DeimosForge::Framework::Game;
void SavingMode::OnGameUpdate(float)
{
    DeimosForge::Debug::Log("saves found: " + std::to_string(Game::GetSaves().size()));
    if (!Game::Save("slot"))
    {
        DeimosForge::Debug::LogError("not saved");
    }
    Game::Quit();
}
void SavingMode::OnGameEnd() {}
)";

    constexpr const char* FailingTest = R"(#include "FailingTest.h"
#include "Level/Level.h"
void FailingTest::OnGameUpdate(float)
{
    GetLevel()->DestroyObject(GetLevel()->FindObjectByName("Marker"));
    Expect(false, "fails on purpose");
    Finish();
}
)";
    constexpr int FailingLine = 6;

    constexpr const char* MayCrashTest = R"(#include "MayCrashTest.h"
#include <cstdlib>
void MayCrashTest::OnGameUpdate(float)
{
    if (std::getenv("DEIMOS_TEST_CRASH"))
    {
        int* volatile nothing = nullptr;
        *nothing = 1;
    }
    Finish();
}
)";

    constexpr const char* NeverFinishingTest = R"(#include "NeverFinishingTest.h"
void NeverFinishingTest::OnGameUpdate(float) {}
)";

    constexpr const char* PassingTest = R"(#include "PassingTest.h"
#include "Level/Level.h"
void PassingTest::OnGameUpdate(float)
{
    Expect(GetLevel()->FindObjectByName("Marker") != nullptr, "The Level was not loaded again");
    Finish();
}
)";

    constexpr const char* ThrowingTest = R"(#include "ThrowingTest.h"
#include <stdexcept>
void ThrowingTest::OnGameUpdate(float)
{
    throw std::runtime_error("thrown on purpose");
}
)";

    struct RunResult
    {
        int exitCode = -1;
        std::string output;
        Serialization::JsonDocument results;
    };

    enum class Program
    {
        Editor,
        Player
    };

    class AutomatedRunTests : public ::testing::Test
    {
    protected:
        static void SetUpTestSuite()
        {
            s_root = std::filesystem::canonical(std::filesystem::temp_directory_path()) / ("DeimosTests_AutomatedRuns_" + Core::Guid::Generate().ToString());
            s_game = s_root / ProjectName;
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(s_game, ProjectName)));
            WriteScript(s_game, "ThrowingMode", GameModeHeader, ThrowingMode);
            WriteScript(s_game, "CrashingMode", GameModeHeader, CrashingMode);
            WriteScript(s_game, "WalkingMode", GameModeHeader, WalkingMode);
            WriteScript(s_game, "Runner", RunnerHeader, Runner);
            WriteScript(s_game, "RunningMode", GameModeHeader, RunningMode);
            WriteScript(s_game, "SavingMode", GameModeHeader, SavingMode);
            WriteScript(s_game, ScriptComponent, ComponentHeader, "#include \"Patrol.h\"\n");
            WriteScript(s_game, "FailingTest", GameTestHeader, FailingTest);
            WriteScript(s_game, "MayCrashTest", GameTestHeader, MayCrashTest);
            WriteScript(s_game, "NeverFinishingTest", GameTestHeader, NeverFinishingTest);
            WriteScript(s_game, "PassingTest", GameTestHeader, PassingTest);
            WriteScript(s_game, "ThrowingTest", GameTestHeader, ThrowingTest);
            CreateLevels();
            RunResult compiled = RunProgram(Program::Editor, { s_game.string(), "--compile" });
            ASSERT_EQ(compiled.exitCode, 0) << compiled.output;
            EXPECT_TRUE(compiled.results[Schema::Succeeded].GetBool());
            EXPECT_STREQ(compiled.results[Schema::Program].GetString(), "DeimosEditor");
        }

        static void TearDownTestSuite()
        {
            std::error_code ignored;
            std::filesystem::remove_all(s_root, ignored);
            s_levels.clear();
        }

        static void WriteScript(const std::filesystem::path& project, const std::string& name, const std::string& header, const std::string& source)
        {
            std::string text = header;
            text.replace(text.find('@'), 1, name);
            ASSERT_TRUE(Core::FileSystem::WriteText(project / "Scripts" / (name + ".h"), text));
            ASSERT_TRUE(Core::FileSystem::WriteText(project / "Scripts" / (name + ".cpp"), source));
        }

        static void CreateLevels()
        {
            Editor::EditorContext context;
            ASSERT_TRUE(Tests::Succeeded(context.GetProjectService().OpenProject(s_game)));
            s_levels[MainLevel] = context.GetProjectService().GetProject().GetStartupLevel();
            for (const char* name : { "ThrowingMode", "CrashingMode", "WalkingMode", "RunningMode", "SavingMode", "Marker" })
            {
                ASSERT_TRUE(context.GetLevelService().NewLevel(std::string("Levels/") + name + ".level"));
                Level::Level& level = *context.GetLevelService().GetEditLevel();
                Level::LevelObject* marker = *level.CreateObject(Level::LevelObject::StaticType());
                marker->SetName("Marker");
                auto component = std::make_unique<Level::MissingComponent>();
                component->SetMissing(ScriptComponent, "{}");
                Level::Level::AttachComponent(*marker, std::move(component));
                if (std::string(name) != "Marker")
                {
                    Serialization::JsonDocument& settings = level.GetSettings();
                    Framework::LevelGameplaySettings::SetClassName(Framework::LevelGameplaySettings::GetOrCreateEntry(settings, Framework::GameplaySlot::GameMode), name, settings.GetAllocator());
                }
                level.GetDefaultCollection()->SetDirty(true);
                ASSERT_TRUE(context.GetLevelService().SaveLevel());
                s_levels[name] = level.GetAsset();
            }
            context.GetProjectService().CloseProject();
        }

        static void UseStartupLevel(const std::filesystem::path& root, const Core::Guid& level)
        {
            Runtime::Project project;
            ASSERT_TRUE(Tests::Succeeded(project.Open(root)));
            project.SetStartupLevel(level);
            ASSERT_TRUE(project.Save());
        }

        static std::filesystem::path CreateEmptyProject(const std::string& name)
        {
            std::filesystem::path root = s_root / name;
            EXPECT_TRUE(Tests::Succeeded(Runtime::Project::Create(root, name)));
            return root;
        }

        static RunResult RunProgram(Program program, std::vector<std::string> arguments, const std::vector<std::string>& environment = {})
        {
            std::filesystem::path results = s_root / "results.json";
            std::error_code ignored;
            std::filesystem::remove(results, ignored);
            std::string executable = program == Program::Player ? Runtime::BuildLayout::PlayerExecutableFileName() : "DeimosEditor";
            arguments.insert(arguments.begin(), (Core::FileSystem::ExecutableDirectory() / executable).string());
            arguments.insert(arguments.end(), { "--results", results.string() });
            std::vector<std::string> variables = Tests::CleanEnvironment(s_root / "Home");
            variables.insert(variables.end(), environment.begin(), environment.end());
            Core::ProcessResult process = Core::Process::Run(arguments, s_root, nullptr, Core::ProcessConsole::Default, variables);
            RunResult run{ .exitCode = process.exitCode, .output = process.output };
            EXPECT_TRUE(Tests::Succeeded(Serialization::LoadJsonFile(results, run.results))) << run.output;
            EXPECT_TRUE(run.results[Schema::Finished].GetBool());
            EXPECT_EQ(run.results[Schema::ExitCode].GetInt(), run.exitCode);
            return run;
        }

        static RunResult PlayLevel(const std::string& level, std::vector<std::string> arguments = { "--frames", "5" })
        {
            UseStartupLevel(s_game, s_levels[level]);
            arguments.insert(arguments.begin(), { "--project", s_game.string() });
            return RunProgram(Program::Player, arguments);
        }

        static RunResult PlayLevelInEditor(const std::string& level, std::vector<std::string> arguments = { "--frames", "5" })
        {
            UseStartupLevel(s_game, s_levels[level]);
            arguments.insert(arguments.begin(), { s_game.string(), "--play" });
            return RunProgram(Program::Editor, arguments);
        }

        static RunResult RunGameTests(std::vector<std::string> arguments, const std::vector<std::string>& environment = {})
        {
            arguments.insert(arguments.begin(), { "--project", s_game.string() });
            return RunProgram(Program::Player, arguments, environment);
        }

        static std::string WalkDistance(const RunResult& run)
        {
            const Serialization::JsonValue& log = run.results[Schema::GameLog];
            return log.Empty() ? std::string() : log[log.Size() - 1][Schema::Message].GetString();
        }

        static void ExpectError(const RunResult& run, const std::string& message)
        {
            EXPECT_EQ(run.exitCode, 1) << run.output;
            EXPECT_NE(run.output.find(message), std::string::npos) << run.output;
        }

        static void ExpectThrownException(const RunResult& run)
        {
            EXPECT_EQ(run.exitCode, 1) << run.output;
            const Serialization::JsonValue& errors = run.results[Schema::Errors];
            ASSERT_EQ(errors.Size(), 1u) << run.output;
            EXPECT_STREQ(errors[0][Schema::File].GetString(), "Scripts/ThrowingMode.cpp");
            EXPECT_EQ(errors[0][Schema::Line].GetInt(), ThrowingLine);
        }

        static std::vector<std::string> Outcomes(const RunResult& run)
        {
            std::vector<std::string> outcomes;
            for (const Serialization::JsonValue& test : run.results[Schema::Tests].GetArray())
            {
                outcomes.push_back(std::string(test[Schema::Name].GetString()) + " " + test[Schema::Outcome].GetString());
            }
            return outcomes;
        }

        static inline std::filesystem::path s_root;
        static inline std::filesystem::path s_game;
        static inline std::map<std::string, Core::Guid> s_levels;
    };
}

TEST_F(AutomatedRunTests, CleanRunSucceeds)
{
    std::filesystem::path screenshot = s_root / "shot.png";
    RunResult run = PlayLevel(MainLevel, { "--frames", "5", "--screenshot", screenshot.string() });
    EXPECT_EQ(run.exitCode, 0) << run.output;
    EXPECT_TRUE(run.results[Schema::Succeeded].GetBool());
    EXPECT_EQ(run.results[Schema::Frames].GetInt(), 5);
    EXPECT_EQ(run.results[Schema::Errors].Size(), 0u);
    EXPECT_EQ(run.results[Schema::Screenshots].Size(), 1u);
    EXPECT_TRUE(std::filesystem::exists(screenshot));
}

TEST_F(AutomatedRunTests, AScreenshotThatCannotBeSavedFailsTheRun)
{
    std::filesystem::path screenshot = s_root / "Missing" / "shot.png";
    ExpectError(PlayLevel(MainLevel, { "--frames", "1", "--screenshot", screenshot.string() }), Core::Text(Core::EngineText::ScreenshotFailed, screenshot.string()));
}

TEST_F(AutomatedRunTests, AnExceptionFailsTheRunWithItsLine)
{
    ExpectThrownException(PlayLevel("ThrowingMode"));
    ExpectThrownException(PlayLevelInEditor("ThrowingMode"));
}

TEST_F(AutomatedRunTests, AMemoryFaultEndsThePlayer)
{
    RunResult run = PlayLevel("CrashingMode");
    EXPECT_EQ(run.exitCode, 3) << run.output;
    EXPECT_FALSE(run.results[Schema::Succeeded].GetBool());
}

TEST_F(AutomatedRunTests, InputMovesAnObjectTheSameDistanceEveryTime)
{
    std::filesystem::path input = s_root / "walk.json";
    ASSERT_TRUE(Core::FileSystem::WriteText(input, R"([{ "frame": 5, "key": "D", "down": true }, { "frame": 25, "key": "D", "down": false }])"));
    std::vector<std::string> arguments = { "--frames", "40", "--input", input.string() };
    RunResult first = PlayLevel("WalkingMode", arguments);
    RunResult second = PlayLevel("WalkingMode", arguments);
    RunResult edited = PlayLevelInEditor("WalkingMode", arguments);
    EXPECT_EQ(first.exitCode, 0) << first.output;
    EXPECT_EQ(edited.exitCode, 0) << edited.output;
    EXPECT_TRUE(WalkDistance(first).starts_with("walked 1.0")) << WalkDistance(first);
    EXPECT_EQ(WalkDistance(first), WalkDistance(second));
    EXPECT_EQ(WalkDistance(first), WalkDistance(edited));
}

TEST_F(AutomatedRunTests, EveryRunStartsWithoutSavesAndEndsWhenTheGameQuits)
{
    for (const RunResult& run : { PlayLevel("SavingMode"), PlayLevel("SavingMode") })
    {
        EXPECT_EQ(run.exitCode, 0) << run.output;
        EXPECT_EQ(run.results[Schema::Frames].GetInt(), 1);
        EXPECT_NE(run.output.find("saves found: 0"), std::string::npos) << run.output;
    }
    EXPECT_TRUE(std::filesystem::exists(s_game / "Cache" / "AutomatedSaves" / "slot.save"));
    EXPECT_FALSE(std::filesystem::exists(s_game / "Cache" / "Saves"));
}

TEST_F(AutomatedRunTests, ChangedScriptsAreNotPlayed)
{
    std::filesystem::path script = s_game / "Scripts" / "PassingTest.cpp";
    std::filesystem::file_time_type written = std::filesystem::last_write_time(script);
    std::filesystem::last_write_time(script, std::filesystem::file_time_type::clock::now() + std::chrono::hours(1));
    RunResult run = PlayLevel(MainLevel);
    std::filesystem::last_write_time(script, written);
    ExpectError(run, Core::Text(Core::EngineText::PlayerScriptsNotCompiled));
    EXPECT_STREQ(run.results[Schema::Project].GetString(), ProjectName);
}

TEST_F(AutomatedRunTests, BrokenScriptsAreNeverPlayed)
{
    std::filesystem::path project = CreateEmptyProject("BrokenGame");
    WriteScript(project, "ThrowingMode", GameModeHeader, std::string(ThrowingMode) + "broken\n");
    ExpectError(RunProgram(Program::Player, { "--project", project.string(), "--frames", "1" }), Core::Text(Core::EngineText::PlayerScriptsNotCompiled));

    RunResult compiled = RunProgram(Program::Editor, { project.string(), "--compile" });
    EXPECT_EQ(compiled.exitCode, 1) << compiled.output;
    const Serialization::JsonValue& errors = compiled.results[Schema::Errors];
    ASSERT_GT(errors.Size(), 0u);
    EXPECT_STREQ(errors[0][Schema::File].GetString(), "Scripts/ThrowingMode.cpp");
    EXPECT_GT(errors[0][Schema::Line].GetInt(), ThrowingLine);

    RunResult played = RunProgram(Program::Editor, { project.string(), "--play", "--frames", "2" });
    EXPECT_EQ(played.exitCode, 1) << played.output;
    EXPECT_EQ(played.output.find(Editor::Text(Editor::EditorText::PlayModeStarted)), std::string::npos) << played.output;
}

TEST_F(AutomatedRunTests, TheEditorKnowsTheScriptsBeforeItOpensTheLevel)
{
    UseStartupLevel(s_game, s_levels["Marker"]);
    RunResult run = RunProgram(Program::Editor, { s_game.string(), "--frames", "1" });
    EXPECT_EQ(run.exitCode, 0) << run.output;
    EXPECT_NE(run.output.find(Editor::Text(Editor::EditorText::OpenedLevel, std::string("Marker"))), std::string::npos) << run.output;
    EXPECT_EQ(run.output.find(Core::Text(Core::EngineText::MissingComponentType, std::string(ScriptComponent))), std::string::npos) << run.output;
}

TEST_F(AutomatedRunTests, ClosingAProjectDoesNotReportItsScriptsAsMissing)
{
    UseStartupLevel(s_game, s_levels["Marker"]);
    RunResult run = RunProgram(Program::Editor, { s_game.string(), "--frames", "1" });
    EXPECT_EQ(run.exitCode, 0) << run.output;
    EXPECT_EQ(run.output.find(Core::Text(Core::EngineText::ReloadComponentMissing, std::string(ScriptComponent))), std::string::npos) << run.output;
}

TEST_F(AutomatedRunTests, AMissingStartupLevelFailsTheRun)
{
    std::filesystem::path project = CreateEmptyProject("NoLevelGame");
    UseStartupLevel(project, Core::Guid::Generate());
    EXPECT_EQ(RunProgram(Program::Player, { "--project", project.string(), "--frames", "1" }).exitCode, 1);
    ExpectError(RunProgram(Program::Editor, { project.string(), "--frames", "1" }), Editor::Text(Editor::EditorText::StartupLevelMissing));
}

TEST_F(AutomatedRunTests, TheEditorReportsWhatItCannotDo)
{
    std::filesystem::path missing = s_root / "Nowhere";
    EXPECT_EQ(RunProgram(Program::Editor, { missing.string(), "--frames", "2" }).exitCode, 1);
    std::filesystem::path project = CreateEmptyProject("PlainGame");
    ExpectError(RunProgram(Program::Editor, { project.string(), "--frames", "1", "--select", "Nobody" }), Editor::Text(Editor::EditorText::SelectedObjectMissing, std::string("Nobody")));
    ExpectError(RunProgram(Program::Player, { "--project", project.string(), "--test" }), Core::Text(Core::EngineText::NoGameTests));
}

TEST_F(AutomatedRunTests, ABuildKeepsItsResults)
{
    UseStartupLevel(s_game, s_levels[MainLevel]);
    RunResult run = RunProgram(Program::Editor, { s_game.string(), "--build" });
    EXPECT_EQ(run.exitCode, 0) << run.output;
    EXPECT_STREQ(run.results[Schema::Project].GetString(), ProjectName);
}

TEST_F(AutomatedRunTests, EveryGameTestGetsItsOwnResult)
{
    RunResult run = RunGameTests({ "--test" });
    EXPECT_EQ(run.exitCode, 1) << run.output;
    EXPECT_EQ(Outcomes(run), (std::vector<std::string>{ "FailingTest Failed", "MayCrashTest Passed", "NeverFinishingTest Failed", "PassingTest Passed", "ThrowingTest Failed" })) << run.output;
    const Serialization::JsonValue& tests = run.results[Schema::Tests];
    const Serialization::JsonValue& failure = tests[0][Schema::Failures][0];
    EXPECT_STREQ(failure[Schema::Message].GetString(), "fails on purpose");
    EXPECT_STREQ(failure[Schema::File].GetString(), "Scripts/FailingTest.cpp");
    EXPECT_EQ(failure[Schema::Line].GetInt(), FailingLine);
    EXPECT_EQ(tests[2][Schema::Frames].GetInt(), 30);
}

TEST_F(AutomatedRunTests, OneGameTestCanBeNamed)
{
    RunResult run = RunGameTests({ "--test-name", "PassingTest" });
    EXPECT_EQ(run.exitCode, 0) << run.output;
    EXPECT_EQ(Outcomes(run), (std::vector<std::string>{ "PassingTest Passed" }));
    ExpectError(RunGameTests({ "--test-name", "NoSuchTest" }), Core::Text(Core::EngineText::UnknownGameTest, std::string("NoSuchTest")));
}

TEST_F(AutomatedRunTests, AMemoryFaultLeavesTheOtherGameTestsNotRun)
{
    RunResult run = RunGameTests({ "--test" }, { std::string(CrashVariable) + "=1" });
    EXPECT_EQ(run.exitCode, 3) << run.output;
    EXPECT_EQ(Outcomes(run), (std::vector<std::string>{ "FailingTest Failed", "MayCrashTest Failed", "NeverFinishingTest NotRun", "PassingTest NotRun", "ThrowingTest NotRun" })) << run.output;
}

TEST_F(AutomatedRunTests, AProfileNamesTheProjectsOwnComponent)
{
    std::filesystem::path profile = s_root / "profile.json";
    RunResult run = PlayLevel(MainLevel, { "--level", "Levels/RunningMode.level", "--frames", "90", "--profile", profile.string() });
    EXPECT_EQ(run.exitCode, 0) << run.output;
    Serialization::JsonDocument document;
    ASSERT_TRUE(Tests::Succeeded(Serialization::LoadJsonFile(profile, document)));
    EXPECT_STREQ(document[ProfileSchema::Level].GetString(), "Levels/RunningMode.level");
    EXPECT_EQ(document[ProfileSchema::Frames].GetInt(), 30);
    EXPECT_GT(document[ProfileSchema::Cpu][ProfileSchema::Median].GetDouble(), 0.0);
    std::map<std::string, double> calls;
    for (const Serialization::JsonValue& scope : document[ProfileSchema::Scopes].GetArray())
    {
        calls[scope[ProfileSchema::Path].GetString()] = scope[ProfileSchema::Calls].GetDouble();
    }
    EXPECT_EQ(calls["Level.Update/Updates/Runner"], 1.0);
}

TEST_F(AutomatedRunTests, AFailedProfileRunIsReported)
{
    std::string profile = (s_root / "failed.json").string();
    ExpectThrownException(PlayLevel("ThrowingMode", { "--frames", "61", "--profile", profile }));
    ExpectError(PlayLevel(MainLevel, { "--frames", "1", "--level", "Levels/Nowhere.level" }), Core::Text(Core::EngineText::LevelNotFound, std::string("Levels/Nowhere.level")));
}

TEST_F(AutomatedRunTests, AProfileNeedsEnoughFramesAndALevelNeedsAProject)
{
    std::string player = (Core::FileSystem::ExecutableDirectory() / Runtime::BuildLayout::PlayerExecutableFileName()).string();
    for (const std::vector<std::string>& arguments : std::vector<std::vector<std::string>>{ { player, "--profile", "p.json" }, { player, "--profile", "p.json", "--frames", "60" }, { player, "--level", "a.level", "--frames", "1" } })
    {
        Core::ProcessResult run = Core::Process::Run(arguments, s_root, nullptr, Core::ProcessConsole::Default, Tests::CleanEnvironment(s_root / "Home"));
        EXPECT_EQ(run.exitCode, 1) << run.output;
        EXPECT_NE(run.output.find(arguments[1]), std::string::npos) << run.output;
    }
}

TEST_F(AutomatedRunTests, PackagesAreListedAddedAndRemoved)
{
    std::filesystem::path root = CreateEmptyProject("PackageRuns");
    auto packageNames = [](const RunResult& run)
    {
        std::vector<std::string> names;
        for (const Serialization::JsonValue& package : run.results[Schema::Packages].GetArray())
        {
            names.push_back(package["name"].GetString());
        }
        return names;
    };
    RunResult listed = RunProgram(Program::Editor, { root.string(), "--list-packages" });
    EXPECT_EQ(listed.exitCode, 0) << listed.output;
    EXPECT_TRUE(packageNames(listed).empty());

    std::filesystem::path story = s_root / "Story";
    Core::Version engine = Core::Version::Engine();
    ASSERT_TRUE(Core::FileSystem::WriteText(story / "Package.json", std::format(R"({{ "name": "Story", "version": "1.0.0", "engine": "{}.{}", "dependencies": [ {{ "name": "UI" }} ] }})", engine.major, engine.minor)));
    RunResult added = RunProgram(Program::Editor, { root.string(), "--add-package", "../Story" });
    EXPECT_EQ(added.exitCode, 0) << added.output;
    EXPECT_EQ(packageNames(added), (std::vector<std::string>{ "Story", "UI" }));

    RunResult refused = RunProgram(Program::Editor, { root.string(), "--remove-package", "UI" });
    EXPECT_EQ(refused.exitCode, 1) << refused.output;
    ASSERT_EQ(refused.results[Schema::Errors].Size(), 1u);
    EXPECT_NE(std::string(refused.results[Schema::Errors][0][Schema::Message].GetString()).find("'Story'"), std::string::npos) << refused.output;
    EXPECT_EQ(packageNames(refused).size(), 2u);

    RunResult removed = RunProgram(Program::Editor, { root.string(), "--remove-package", "Story" });
    EXPECT_EQ(removed.exitCode, 0) << removed.output;
    EXPECT_EQ(packageNames(removed), std::vector<std::string>{ "UI" });
    EXPECT_EQ(RunProgram(Program::Editor, { "--list-packages" }).exitCode, 1);
}

TEST_F(AutomatedRunTests, AnOlderProjectIsUpgraded)
{
    std::filesystem::path root = CreateEmptyProject("OlderProject");
    std::filesystem::path file = root / Runtime::Project::FileName;
    std::optional<std::string> settings = Core::FileSystem::ReadText(file);
    ASSERT_TRUE(settings);
    ASSERT_TRUE(Core::FileSystem::WriteText(file, Core::ReplaceAll(*settings, Core::EngineVersion, "0.1.0")));
    RunResult refused = RunProgram(Program::Editor, { root.string(), "--list-packages" });
    EXPECT_EQ(refused.exitCode, 1) << refused.output;
    RunResult upgraded = RunProgram(Program::Editor, { root.string(), "--upgrade" });
    EXPECT_EQ(upgraded.exitCode, 0) << upgraded.output;
    EXPECT_TRUE(Tests::Succeeded(Runtime::ProjectUpgrade::RequireCompatible(root)));
    RunResult again = RunProgram(Program::Editor, { root.string(), "--upgrade" });
    EXPECT_EQ(again.exitCode, 1) << again.output;
}
