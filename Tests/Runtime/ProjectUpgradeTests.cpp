#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Core/EngineInfo.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Version.h"
#include "EditorContext.h"
#include "Framework/Camera.h"
#include "HotReload.h"
#include "Level/Level.h"
#include "Level/LevelSerializer.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/Project.h"
#include "Runtime/ProjectUpgrade.h"
#include "Serialization/Json.h"
#include "System/SampleProjectTests.h"
#include "UI/CameraScreen.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/stat.h>
#endif

using namespace DeimosForge;
using Runtime::ProjectCompatibility;
namespace ProjectUpgrade = Runtime::ProjectUpgrade;

namespace
{
    std::vector<int> s_ran;

    Core::Result<void> Fail(Runtime::Project& project)
    {
        Core::FileSystem::WriteText(project.GetAssetsDirectory() / "Note.txt", "half changed");
        Core::FileSystem::WriteText(project.GetAssetsDirectory() / "Added.txt", "added");
        return Core::Error(Core::EngineText::ProjectInvalid);
    }

    template <int Id>
    Core::Result<void> Record(Runtime::Project&)
    {
        s_ran.push_back(Id);
        return {};
    }

    class UnreadableFile
    {
    public:
#if defined(_WIN32)
        explicit UnreadableFile(const std::filesystem::path& path) : m_handle(CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {}
        ~UnreadableFile() { CloseHandle(m_handle); }

    private:
        HANDLE m_handle;
#else
        explicit UnreadableFile(const std::filesystem::path& path) : m_path(path) { std::filesystem::permissions(m_path, std::filesystem::perms::none); }
        ~UnreadableFile() { std::filesystem::permissions(m_path, std::filesystem::perms::owner_all); }

    private:
        std::filesystem::path m_path;
#endif
    };

    class ProjectUpgradeTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_parent = Tests::MakeTempDirectory("Upgrade");
            m_root = m_parent / std::filesystem::path(u8"My G\u0101me");
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(m_root, "Game")));
            Core::FileSystem::WriteText(m_root / "Assets" / "Note.txt", "original");
            Core::FileSystem::WriteText(m_root / "Cache" / "Big.bin", "cache");
            Core::FileSystem::WriteText(m_root / "Binaries" / "Game.bin", "binary");
        }

        void TearDown() override
        {
            Assets::AssetDatabase::Get().Close();
            std::error_code error;
            std::filesystem::remove_all(m_parent, error);
        }

        void SetVersion(const char* version)
        {
            Serialization::JsonDocument document;
            ASSERT_TRUE(Serialization::LoadJsonFile(m_root / Runtime::Project::FileName, document));
            document.RemoveMember("engineVersion");
            if (version)
            {
                Serialization::SetMember(document, "engineVersion", Serialization::MakeString(version, document.GetAllocator()), document.GetAllocator());
            }
            ASSERT_TRUE(Serialization::SaveJsonFile(m_root / Runtime::Project::FileName, document));
        }

        ProjectCompatibility Compatibility() const
        {
            Core::Result<Runtime::ProjectVersionStatus> status = ProjectUpgrade::Inspect(m_root);
            EXPECT_TRUE(Tests::Succeeded(status));
            return status->compatibility;
        }

        static std::map<std::string, std::string> Files(const std::filesystem::path& root)
        {
            std::map<std::string, std::string> files;
            for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(root))
            {
                files[std::filesystem::relative(entry.path(), root).generic_string()] = entry.is_directory() ? "" : Core::FileSystem::ReadText(entry.path()).value_or("unreadable");
            }
            return files;
        }

        static std::map<std::string, std::string> SourceFiles(const std::filesystem::path& root)
        {
            std::map<std::string, std::string> files = Files(root);
            std::erase_if(files, [](const auto& file) { return file.first.starts_with("Cache") || file.first.starts_with("Binaries"); });
            return files;
        }

        std::filesystem::path m_parent;
        std::filesystem::path m_root;
    };
}

TEST_F(ProjectUpgradeTests, ComparesProjectAndEngineVersions)
{
    Core::Version engine = Core::Version::Engine();
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Compatible);
    SetVersion(Core::Version{ engine.major, engine.minor, engine.patch + 5 }.ToString().c_str());
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Compatible);
    SetVersion(Core::Version{ engine.major, engine.minor + 1, 0 }.ToString().c_str());
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Newer);
    for (const char* older : { "0.0.9", "nonsense", "", static_cast<const char*>(nullptr) })
    {
        SetVersion(older);
        EXPECT_EQ(Compatibility(), ProjectCompatibility::Older);
    }
}

TEST_F(ProjectUpgradeTests, RefusingAProjectLeavesEveryFileUnchanged)
{
    Editor::EditorContext context;
    for (const auto& [version, error] : { std::pair("0.0.9", Core::EngineText::ProjectNeedsUpgrade), std::pair("99.0.0", Core::EngineText::ProjectNeedsNewerEngine) })
    {
        SetVersion(version);
        std::map<std::string, std::string> before = Files(m_parent);
        Core::Result<void> opened = context.GetProjectService().OpenProject(m_root);
        ASSERT_FALSE(opened);
        EXPECT_EQ(opened.GetError().GetId(), error);
        EXPECT_FALSE(context.GetProjectService().HasProject());
        EXPECT_EQ(Files(m_parent), before);
    }
    ASSERT_FALSE(ProjectUpgrade::Upgrade(m_root));
}

TEST_F(ProjectUpgradeTests, SavingKeepsTheVersionTheProjectWasMadeWith)
{
    std::string patch = Core::Version{ Core::Version::Engine().major, Core::Version::Engine().minor, 42 }.ToString();
    SetVersion(patch.c_str());
    Runtime::Project project;
    ASSERT_TRUE(Tests::Succeeded(project.Open(m_root)));
    ASSERT_TRUE(project.Save());
    Serialization::JsonDocument saved;
    ASSERT_TRUE(Serialization::LoadJsonFile(m_root / Runtime::Project::FileName, saved));
    EXPECT_EQ(Serialization::GetString(saved, "engineVersion"), patch);
}

TEST_F(ProjectUpgradeTests, UpgradingBacksUpTheProjectFirst)
{
    SetVersion("0.0.9");
    std::map<std::string, std::string> before = SourceFiles(m_root);
    Core::Result<std::filesystem::path> backup = ProjectUpgrade::Upgrade(m_root);
    ASSERT_TRUE(Tests::Succeeded(backup));
    EXPECT_EQ(backup->filename(), std::filesystem::path(u8"My G\u0101me Backup 0.0.9"));
    EXPECT_EQ(Files(*backup), before);
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Compatible);
    EXPECT_FALSE(std::filesystem::exists(m_root / Runtime::ProjectLayout::UpgradeMarkerFileName));
    EXPECT_TRUE(std::filesystem::exists(m_root / "Cache" / "Big.bin"));

    SetVersion("0.0.9");
    Core::Result<std::filesystem::path> second = ProjectUpgrade::Upgrade(m_root);
    ASSERT_TRUE(Tests::Succeeded(second));
    EXPECT_EQ(second->filename(), std::filesystem::path(u8"My G\u0101me Backup 0.0.9 2"));
    EXPECT_EQ(Files(*backup), before);
}

TEST_F(ProjectUpgradeTests, RunsOnlyNewerMigrationsInOrder)
{
    const Runtime::ProjectMigration migrations[] = { { { 0, 0, 5 }, &Record<1> }, { { 0, 0, 9 }, &Record<2> }, { { 0, 1, 0 }, &Record<3> }, { { 0, 2, 0 }, &Record<4> } };
    s_ran.clear();
    SetVersion("0.0.9");
    ASSERT_TRUE(Tests::Succeeded(ProjectUpgrade::Upgrade(m_root, migrations)));
    EXPECT_EQ(s_ran, (std::vector<int>{ 3, 4 }));
    EXPECT_TRUE(std::ranges::is_sorted(Runtime::ProjectMigrations(), {}, &Runtime::ProjectMigration::version));
    EXPECT_LE(Runtime::ProjectMigrations().back().version, Core::Version::Engine());
}

TEST_F(ProjectUpgradeTests, AnInterruptedUpgradeCanBeRestored)
{
    const Runtime::ProjectMigration migrations[] = { { { 0, 2, 0 }, &Fail } };
    SetVersion("0.0.9");
    std::map<std::string, std::string> before = Files(m_root);
    Core::Result<std::filesystem::path> upgraded = ProjectUpgrade::Upgrade(m_root, migrations);
    ASSERT_FALSE(upgraded);
    EXPECT_EQ(upgraded.GetError().GetId(), Core::EngineText::ProjectUpgradeFailed);
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Interrupted);
    EXPECT_FALSE(ProjectUpgrade::Upgrade(m_root));

    std::filesystem::remove(m_root / Runtime::Project::FileName);
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Interrupted);

    Core::Result<std::filesystem::path> replaced = ProjectUpgrade::Restore(m_root);
    ASSERT_TRUE(Tests::Succeeded(replaced));
    EXPECT_EQ(Files(m_root), before);
    EXPECT_EQ(Core::FileSystem::ReadText(*replaced / "Assets" / "Added.txt"), "added");
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Older);
    EXPECT_FALSE(ProjectUpgrade::Restore(m_root));
}

TEST_F(ProjectUpgradeTests, NothingChangesWhenTheBackupFails)
{
    SetVersion("0.0.9");
    std::map<std::string, std::string> before = Files(m_parent);
    {
        UnreadableFile locked(m_root / "Assets" / "Note.txt");
        Core::Result<std::filesystem::path> upgraded = ProjectUpgrade::Upgrade(m_root);
        ASSERT_FALSE(upgraded);
        EXPECT_EQ(upgraded.GetError().GetId(), Core::EngineText::ProjectBackupFailed);
    }
    EXPECT_EQ(Files(m_parent), before);
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Older);
}

#if !defined(_WIN32)
TEST_F(ProjectUpgradeTests, PipesAreLeftOutOfTheBackup)
{
    SetVersion("0.0.9");
    for (const std::filesystem::path& pipe : { m_root / "Pipe", m_root / "Assets" / "Pipe" })
    {
        ASSERT_EQ(mkfifo(pipe.c_str(), S_IRUSR | S_IWUSR), 0);
    }
    Core::Result<std::filesystem::path> backup = ProjectUpgrade::Upgrade(m_root);
    ASSERT_TRUE(Tests::Succeeded(backup));
    EXPECT_EQ(Core::FileSystem::ReadText(*backup / "Assets" / "Note.txt"), "original");
    EXPECT_FALSE(std::filesystem::exists(*backup / "Pipe"));
    EXPECT_FALSE(std::filesystem::exists(*backup / "Assets" / "Pipe"));
    EXPECT_TRUE(std::filesystem::is_fifo(m_root / "Assets" / "Pipe"));
    EXPECT_EQ(Compatibility(), ProjectCompatibility::Compatible);
}
#endif

TEST_F(ProjectUpgradeTests, AnUpgradedProjectHasEveryPackageAndItsScriptsCompile)
{
    SetVersion("0.2.0");
    std::filesystem::remove(m_root / "Packages.json");
    std::filesystem::path scripts = m_root / "Scripts";
    ASSERT_TRUE(Core::FileSystem::WriteText(scripts / "Qualified.cpp", R"(#include "Rendering/SpriteRenderer.h"
#include "Rendering/Tilemap.h"
DeimosForge::Rendering::SpriteRenderer* s_sprite = nullptr;
namespace DeimosForge { Rendering::TilePosition s_position; }
)"));
    ASSERT_TRUE(Core::FileSystem::WriteText(scripts / "Imported.cpp", R"(#include "Rendering/SpriteSheet.h"
#include "Rendering/TileSet.h"
using DeimosForge::Rendering::SpriteSheet;
using DeimosForge::Rendering::TileSet;
SpriteSheet* s_sheet = nullptr;
TileSet* s_tiles = nullptr;
)"));
    ASSERT_TRUE(Core::FileSystem::WriteText(scripts / "Opened.cpp", R"(#include "Rendering/SpriteAnimator.h"
using namespace DeimosForge::Rendering;
SpriteAnimator* s_animator = nullptr;
)"));
    std::string untouched = R"(#include "Rendering/Material.h"
using namespace DeimosForge::Rendering;
namespace Rendering { struct SpriteSheetView {}; }
struct MySpriteSheet {};
Rendering::SpriteSheetView s_view;
)";
    ASSERT_TRUE(Core::FileSystem::WriteText(scripts / "Untouched.h", untouched));

    ASSERT_TRUE(Tests::Succeeded(ProjectUpgrade::Upgrade(m_root)));
    EXPECT_EQ(Core::FileSystem::ReadText(scripts / "Untouched.h"), untouched);
    Editor::EditorContext context;
    ASSERT_TRUE(Tests::Succeeded(context.GetProjectService().OpenProject(m_root)));
    EXPECT_EQ(context.GetProjectService().GetProject().GetPackages().GetAll(), Runtime::EnginePackages::AllPackages().GetAll());
    {
        Editor::HotReload reload(context);
        EXPECT_TRUE(Tests::Compile(reload)) << reload.GetStatusText();
        reload.OnProjectClosed();
    }
    context.GetProjectService().CloseProject();
}

TEST_F(ProjectUpgradeTests, CameraScreensMoveToTheirComponent)
{
    constexpr const char* OwnScreen = "00000000000000aa00000000000000aa";
    constexpr const char* OtherScreen = "00000000000000bb00000000000000bb";
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    database.Open(m_root);
    auto createCamera = [&](const char* path, const std::string& screen)
    {
        Level::Level level("Authoring");
        Level::LevelObject* camera = *level.CreateObject(Framework::Camera::StaticType());
        Serialization::JsonDocument document;
        Level::LevelSerializer::MakeLevelObjectDocument(*camera, document, Assets::AssetTypeFromPath(path));
        Serialization::JsonValue value = screen.empty() ? Serialization::JsonValue() : Serialization::MakeString(screen, document.GetAllocator());
        Serialization::SetMember(document["root"]["properties"], "m_activeScreen", std::move(value), document.GetAllocator());
        return std::pair(database.CreateJsonAsset(path, document), camera->GetId());
    };
    auto createVariant = [&](const char* path, const std::pair<Core::Guid, Core::Guid>& base)
    {
        Serialization::JsonDocument document;
        EXPECT_TRUE(Serialization::ParseJson(R"({ "$asset": "LevelObjectVariant", "version": 1, "root": { "id": "00000000000000cc00000000000000cc", "levelObject": ")" + base.first.ToString() + R"(", "overrides": [ { "target": ")" + base.second.ToString() + R"(", "property": "m_activeScreen", "value": ")" + OtherScreen + R"(" } ] } })", document));
        return database.CreateJsonAsset(path, document);
    };
    std::pair<Core::Guid, Core::Guid> own = createCamera("Own.template", OwnScreen);
    std::pair<Core::Guid, Core::Guid> empty = createCamera("Empty.template", "");
    Core::Guid ownVariant = createVariant("Own.variant", own);
    Core::Guid emptyVariant = createVariant("Empty.variant", empty);
    database.Close();
    std::filesystem::path script = m_root / "Scripts" / "Menu.cpp";
    ASSERT_TRUE(Core::FileSystem::WriteText(script, "\ncamera->SetActiveScreen(menu);\nResetActiveScreens();\n"));

    SetVersion("0.2.0");
    Core::Log::Clear();
    ASSERT_TRUE(Tests::Succeeded(ProjectUpgrade::Upgrade(m_root)));
    std::vector<std::string> warnings;
    Core::Log::ForEach([&](const Core::LogEntry& entry)
    {
        if (entry.level == Core::LogLevel::Warning)
        {
            warnings.push_back(entry.message);
        }
    });
    ASSERT_EQ(warnings.size(), 1u);
    EXPECT_NE(warnings.front().find("Menu.cpp:2:"), std::string::npos) << warnings.front();

    database.Open(m_root);
    auto expectScreen = [](const Core::Guid& asset, const char* screen)
    {
        Level::Level level("Opened");
        Core::Result<Level::LevelObject*> camera = Level::LevelSerializer::OpenAsset(level, nullptr, asset);
        ASSERT_TRUE(Tests::Succeeded(camera));
        const UI::CameraScreen* component = (*camera)->GetComponent<UI::CameraScreen>();
        ASSERT_NE(component, nullptr);
        EXPECT_EQ(component->GetScreen().guid, Core::Guid::Parse(screen));
    };
    expectScreen(own.first, OwnScreen);
    expectScreen(ownVariant, OtherScreen);
    expectScreen(empty.first, "");
    expectScreen(emptyVariant, OtherScreen);
}
