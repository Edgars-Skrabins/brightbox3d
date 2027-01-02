#include "System/SampleProjectTests.h"

#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/SharedLibrary.h"
#include "Framework/LevelGameplaySettings.h"
#include "GameBuilder.h"
#include "Reflection/TypeRegistry.h"
#include "Runtime/BuildLayout.h"

#include <chrono>
#include <cstdlib>
#include <thread>

namespace DeimosForge::Tests
{
    namespace
    {
        constexpr const char* PackagedFrames = "150";

        void CopyFolder(const std::filesystem::path& from, const std::filesystem::path& to)
        {
            std::filesystem::create_directories(to.parent_path());
            std::filesystem::copy(from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
            std::filesystem::path meta = from.string() + ".meta";
            if (std::filesystem::exists(meta))
            {
                std::filesystem::copy_file(meta, to.string() + ".meta", std::filesystem::copy_options::overwrite_existing);
            }
        }
    }

    bool Compile(Editor::HotReload& reload)
    {
        reload.RequestCompile();
        auto start = std::chrono::steady_clock::now();
        do
        {
            reload.Update();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
        return reload.GetState() == Editor::CompileState::Succeeded;
    }

    Core::Guid FindAsset(const std::string& path)
    {
        const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecordByPath(path);
        return record ? record->guid : Core::Guid{};
    }

    std::filesystem::path SampleProjectTests::GetSampleRoot() const
    {
        return std::filesystem::path(DEIMOS_SAMPLES_DIR) / m_sample.name;
    }

    void SampleProjectTests::TearDown()
    {
        m_reload.reset();
        m_context.reset();
        Runtime::ProjectProfile::Apply(Runtime::ProjectKind::Game3D, {}, {});
        std::error_code ignored;
        std::filesystem::remove_all(m_root, ignored);
    }

    void SampleProjectTests::CreateProject()
    {
        m_root = MakeTempDirectory(m_sample.name);
        ASSERT_TRUE(Succeeded(Runtime::Project::Create(m_root, m_sample.name, m_sample.kind)));
        ASSERT_TRUE(Succeeded(Runtime::ProjectPackages(m_sample.packages).Save(m_root)));
        for (const std::string& folder : m_sample.copiedFolders)
        {
            CopyFolder(GetSampleRoot() / folder, m_root / folder);
        }
        m_context = std::make_unique<Editor::EditorContext>();
        ASSERT_TRUE(Succeeded(m_context->GetProjectService().OpenProject(m_root)));
    }

    void SampleProjectTests::CompileGameCode()
    {
        m_reload = std::make_unique<Editor::HotReload>(*m_context);
        ASSERT_TRUE(Compile(*m_reload)) << m_reload->GetStatusText();
        for (const std::string& type : m_sample.gameplayTypes)
        {
            ASSERT_NE(Reflection::TypeRegistry::Find(type), nullptr) << type;
        }
    }

    void SampleProjectTests::AuthorGameplaySettings(Level::Level& level, const Core::Guid& player, const std::string& gameModeClass, const std::string& levelBehavior)
    {
        using Framework::GameplaySlot;
        using Framework::LevelGameplaySettings;
        Serialization::JsonDocument& settings = level.GetSettings();
        auto& allocator = settings.GetAllocator();
        Serialization::JsonValue& gameMode = LevelGameplaySettings::GetOrCreateEntry(settings, GameplaySlot::GameMode);
        LevelGameplaySettings::SetClassName(gameMode, gameModeClass, allocator);
        Serialization::SetMember(LevelGameplaySettings::GetObjectSettings(gameMode, allocator), "m_defaultPlayable", Serialization::MakeString(player.ToString(), allocator), allocator);
        if (!levelBehavior.empty())
        {
            LevelGameplaySettings::SetClassName(LevelGameplaySettings::GetOrCreateEntry(settings, GameplaySlot::LevelBehavior), levelBehavior, allocator);
        }
    }

    void SampleProjectTests::AuthorLevels()
    {
        Editor::LevelService& levels = m_context->GetLevelService();
        for (const std::string& name : m_sample.furtherLevels)
        {
            ASSERT_TRUE(levels.NewLevel(Runtime::ProjectLayout::LevelAssetPath(name)));
            ASSERT_NO_FATAL_FAILURE(AuthorFurtherLevel(*levels.GetEditLevel()));
            ASSERT_NO_FATAL_FAILURE(SaveAuthoredLevel());
        }
        ASSERT_TRUE(levels.OpenLevel(m_context->GetProjectService().GetProject().GetStartupLevel()));
        ASSERT_NO_FATAL_FAILURE(AuthorLevel(*levels.GetEditLevel()));
        SaveAuthoredLevel();
    }

    void SampleProjectTests::SaveAuthoredLevel()
    {
        Level::Level* level = m_context->GetLevelService().GetEditLevel();
        level->GetDefaultCollection()->SetDirty(true);
        ASSERT_TRUE(m_context->GetLevelService().SaveLevel());
    }

    void SampleProjectTests::RunGameTests() const
    {
        std::filesystem::path player = Core::FileSystem::ExecutableDirectory() / Runtime::BuildLayout::PlayerExecutableFileName();
        Core::ProcessResult run = Core::Process::Run({ player.string(), "--project", m_root.string(), "--test" }, m_root);
        EXPECT_EQ(run.exitCode, 0) << run.output;
    }

    void SampleProjectTests::BuildGame()
    {
        m_output = Editor::GameBuilder::DefaultOutput(*m_context);
        ASSERT_TRUE(Succeeded(Editor::GameBuilder::Build(*m_context, m_output)));
        EXPECT_TRUE(std::filesystem::exists(m_output / "Game.json"));
        EXPECT_TRUE(std::filesystem::exists(m_output / "Cooked" / "Manifest.json"));
        EXPECT_TRUE(std::filesystem::exists(m_output / "EngineContent" / "Shaders" / "GBuffer.hlsl"));
        EXPECT_TRUE(std::filesystem::exists(m_output / Core::SharedLibrary::PlatformFileName(m_sample.name)));
        m_reload->OnProjectClosed();
        m_context->GetProjectService().CloseProject();
        if (std::getenv("DEIMOS_EXPORT_SAMPLE"))
        {
            ExportAuthoredAssets();
        }
    }

    void SampleProjectTests::ExportAuthoredAssets() const
    {
        for (const std::string& folder : m_sample.authoredFolders)
        {
            std::filesystem::remove_all(GetSampleRoot() / folder);
            CopyFolder(m_root / folder, GetSampleRoot() / folder);
        }
        std::filesystem::copy_file(m_root / Runtime::Project::FileName, GetSampleRoot() / Runtime::Project::FileName, std::filesystem::copy_options::overwrite_existing);
    }

    Core::ProcessResult SampleProjectTests::RunPackagedGame(const std::filesystem::path& screenshot) const
    {
        std::error_code ignored;
        std::filesystem::remove(screenshot, ignored);
        std::vector<std::string> command = { (m_output / m_sample.name).string(), "--frames", PackagedFrames, "--screenshot", screenshot.string() };
        if (!m_sample.input.empty())
        {
            std::filesystem::path input = m_root / "Input.json";
            EXPECT_TRUE(Core::FileSystem::WriteText(input, m_sample.input));
            command.insert(command.end(), { "--input", input.string() });
        }
        return Core::Process::Run(command, m_output);
    }

    void SampleProjectTests::VerifyRun(const Core::ProcessResult& run, const std::filesystem::path& screenshot) const
    {
        EXPECT_EQ(run.exitCode, 0) << run.output;
        EXPECT_TRUE(std::filesystem::exists(screenshot)) << run.output;
        EXPECT_EQ(run.output.find("[Error]"), std::string::npos) << run.output;
        for (const std::string& line : m_sample.logLines)
        {
            EXPECT_NE(run.output.find(line), std::string::npos) << run.output;
        }
    }

    void SampleProjectTests::AuthorBuildAndRun()
    {
        if (Editor::Toolchain::FindCMake().empty())
        {
            GTEST_SKIP() << "CMake is not available";
        }
        ASSERT_NO_FATAL_FAILURE(CreateProject());
        ASSERT_NO_FATAL_FAILURE(CompileGameCode());
        ASSERT_NO_FATAL_FAILURE(AuthorLevels());
        RunGameTests();
        ASSERT_NO_FATAL_FAILURE(BuildGame());
        std::filesystem::path screenshot = TestOutputPath("DeimosForge_" + m_sample.name + ".png");
        VerifyRun(RunPackagedGame(screenshot), screenshot);
    }
}
