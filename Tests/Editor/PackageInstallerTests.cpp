#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Process.h"
#include "Core/StringUtils.h"
#include "Core/Version.h"
#include "EditorContext.h"
#include "HotReload.h"
#include "Packages/GitPackages.h"
#include "Packages/PackageInstaller.h"
#include "Runtime/ProjectPackages.h"

#include <gtest/gtest.h>

#include <format>

using namespace DeimosForge;
using Runtime::PackageSource;
using Runtime::ProjectPackage;
using Runtime::ProjectPackages;
namespace Installer = Editor::PackageInstaller;

namespace
{
    class PackageInstallerTests : public ::testing::Test
    {
    protected:
        void SetUp() override { ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(m_project, "Game"))); }

        void WritePackage(const std::filesystem::path& folder, const std::string& name, const std::string& version, const std::string& more = {}) const
        {
            Core::Version engine = Core::Version::Engine();
            ASSERT_TRUE(Core::FileSystem::WriteText(folder / "Package.json", std::format(R"({{ "name": "{}", "version": "{}", "engine": "{}.{}"{} }})", name, version, engine.major, engine.minor, more)));
        }

        std::vector<ProjectPackage> GetPackages() const
        {
            Core::Result<ProjectPackages> packages = ProjectPackages::Load(m_project);
            EXPECT_TRUE(Tests::Succeeded(packages));
            return packages ? packages->GetAll() : std::vector<ProjectPackage>();
        }

        void ExpectRefused(const Core::Result<void, Editor::EditorError>& result, Editor::EditorText id, const std::vector<std::string>& named) const
        {
            ASSERT_FALSE(result);
            EXPECT_EQ(result.GetError().GetId(), id);
            for (const std::string& name : named)
            {
                EXPECT_NE(result.GetError().GetText().find("'" + name + "'"), std::string::npos) << result.GetError().GetText();
            }
        }

        std::filesystem::path m_root = std::filesystem::canonical(Tests::MakeTempDirectory("Package Installer"));
        std::filesystem::path m_project = m_root / "Game";
        std::filesystem::path m_shared = m_root / "Shared";
    };

    class GitPackageTests : public PackageInstallerTests
    {
    protected:
        void SetUp() override
        {
            if (Core::Process::Run({ "git", "--version" }).exitCode != 0)
            {
                GTEST_SKIP() << "git is not available";
            }
            ASSERT_NO_FATAL_FAILURE(PackageInstallerTests::SetUp());
            ASSERT_NO_FATAL_FAILURE(WritePackage(m_repository, "Quests", "1.0.0"));
            RunGit({ "init", "--quiet" });
            m_first = Commit();
            RunGit({ "tag", "v1" });
        }

        std::string RunGit(std::vector<std::string> arguments) const
        {
            arguments.insert(arguments.begin(), { "git", "-c", "user.name=Test", "-c", "user.email=test@example.com" });
            std::vector<std::string> environment = Tests::CleanEnvironment(m_root / "Home");
            Core::ProcessResult result = Core::Process::Run(arguments, m_repository, nullptr, Core::ProcessConsole::Default, environment);
            EXPECT_EQ(result.exitCode, 0) << result.output;
            return Core::Trim(result.output);
        }

        std::string Commit() const
        {
            RunGit({ "add", "." });
            RunGit({ "commit", "--quiet", "-m", "Change" });
            return RunGit({ "rev-parse", "HEAD" });
        }

        void MoveTagToNewVersion()
        {
            ASSERT_NO_FATAL_FAILURE(WritePackage(m_repository, "Quests", "1.1.0"));
            m_second = Commit();
            RunGit({ "tag", "--force", "v1" });
        }

        std::string Address(const std::string& revision) const { return m_repository.string() + "#" + revision; }
        std::filesystem::path GetDownload() const { return m_project / "Cache" / "Packages" / "Quests"; }
        bool IsDownloadVersion(const std::string& version) const { return Core::FileSystem::ReadText(GetDownload() / "Package.json").value_or("").find("\"" + version + "\"") != std::string::npos; }

        std::filesystem::path m_repository = m_root / "Repository";
        std::string m_first;
        std::string m_second;
    };
}

TEST_F(PackageInstallerTests, EnginePackagesAndFeaturesAreAddedAndRemoved)
{
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "Sprites/Tilemaps")));
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "Physics")));
    EXPECT_EQ(GetPackages(), (std::vector<ProjectPackage>{ { .name = "Sprites", .features = { "Tilemaps" } }, { .name = "Physics" } }));
    ASSERT_TRUE(Tests::Succeeded(Installer::Remove(m_project, "Sprites/Tilemaps")));
    ASSERT_TRUE(Tests::Succeeded(Installer::Remove(m_project, "Physics")));
    EXPECT_EQ(GetPackages(), (std::vector<ProjectPackage>{ { .name = "Sprites" } }));
    ExpectRefused(Installer::Remove(m_project, "Physics"), Editor::EditorText::PackageNotInProject, { "Physics" });
    ExpectRefused(Installer::Add(m_project, "Sprites/Shadows"), Editor::EditorText::PackageChangeRefused, { "Sprites", "Shadows" });
    ExpectRefused(Installer::Add(m_project, "Networking"), Editor::EditorText::PackageNotFound, { "Networking" });
    EXPECT_EQ(GetPackages().size(), 1u);
}

TEST_F(PackageInstallerTests, AFolderPackageBringsWhatItNeeds)
{
    ASSERT_NO_FATAL_FAILURE(WritePackage(m_shared / "Dialogue", "Dialogue", "1.0.0", R"(, "dependencies": [ { "name": "UI" } ], "features": [ { "name": "Voices", "dependencies": [ { "name": "Physics" } ] } ])"));
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "../Shared/Dialogue")));
    ProjectPackage dialogue{ .name = "Dialogue", .source = PackageSource::Folder, .path = "../Shared/Dialogue", .version = "1.0.0" };
    EXPECT_EQ(GetPackages(), (std::vector<ProjectPackage>{ dialogue, { .name = "UI" } }));
    ExpectRefused(Installer::Remove(m_project, "UI"), Editor::EditorText::PackageChangeRefused, { "Dialogue", "UI" });

    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "Dialogue/Voices")));
    ASSERT_NO_FATAL_FAILURE(WritePackage(m_shared / "Dialogue", "Dialogue", "1.1.0", R"(, "features": [ { "name": "Voices" } ])"));
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "Dialogue")));
    dialogue.version = "1.1.0";
    dialogue.features = { "Voices" };
    EXPECT_EQ(GetPackages(), (std::vector<ProjectPackage>{ dialogue, { .name = "UI" }, { .name = "Physics" } }));
}

TEST_F(PackageInstallerTests, ABrokenPackageCanBeRemovedButBreaksNothingElse)
{
    ASSERT_TRUE(Tests::Succeeded(ProjectPackages({
        { .name = "Gone", .source = PackageSource::Folder, .path = "../Shared/Gone", .version = "1.0.0" },
        { .name = "Lost", .source = PackageSource::Folder, .path = "../Shared/Lost", .version = "1.0.0" } }).Save(m_project)));
    ASSERT_TRUE(Tests::Succeeded(Installer::Remove(m_project, "Gone")));
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "Physics")));
    EXPECT_EQ(GetPackages().size(), 2u);
}

TEST_F(PackageInstallerTests, ScriptsDoNotCompileWithoutEveryPackage)
{
    ASSERT_TRUE(Tests::Succeeded(ProjectPackages({ { .name = "Gone", .source = PackageSource::Folder, .path = "../Shared/Gone", .version = "1.0.0" } }).Save(m_project)));
    Editor::EditorContext context;
    ASSERT_TRUE(Tests::Succeeded(context.GetProjectService().OpenProject(m_project)));
    Editor::HotReload reload(context);
    reload.RequestCompile();
    reload.Update();
    EXPECT_EQ(reload.GetState(), Editor::CompileState::Failed);
    context.GetProjectService().CloseProject();
}

TEST_F(GitPackageTests, ATagIsRecordedAsItsCommit)
{
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, Address("v1"))));
    EXPECT_EQ(GetPackages(), (std::vector<ProjectPackage>{ { .name = "Quests", .source = PackageSource::Git, .url = m_repository.string(), .commit = m_first, .version = "1.0.0" } }));
    EXPECT_TRUE(IsDownloadVersion("1.0.0"));

    ASSERT_NO_FATAL_FAILURE(MoveTagToNewVersion());
    Core::Log::Clear();
    Editor::EditorContext context;
    ASSERT_TRUE(Tests::Succeeded(context.GetProjectService().OpenProject(m_project)));
    EXPECT_TRUE(IsDownloadVersion("1.0.0"));
    std::filesystem::remove_all(m_project / "Cache");
    ASSERT_TRUE(Tests::Succeeded(context.GetProjectService().OpenProject(m_project)));
    EXPECT_TRUE(IsDownloadVersion("1.0.0"));
    EXPECT_TRUE(context.GetProjectService().HasUsablePackages());
    EXPECT_FALSE(Core::Log::HasErrors(Core::LogSource::Engine));
    context.GetProjectService().CloseProject();

    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, Address("v1"))));
    EXPECT_EQ(GetPackages().front().commit, m_second);
    EXPECT_TRUE(IsDownloadVersion("1.1.0"));
    ASSERT_TRUE(Tests::Succeeded(Installer::Remove(m_project, "Quests")));
    EXPECT_FALSE(std::filesystem::exists(GetDownload()));
}

TEST_F(GitPackageTests, BranchesAndCommitsCanBeNamed)
{
    std::string branch = RunGit({ "rev-parse", "--abbrev-ref", "HEAD" });
    ASSERT_NO_FATAL_FAILURE(MoveTagToNewVersion());
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, Address(m_first))));
    EXPECT_EQ(GetPackages().front().commit, m_first);
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, Address(branch))));
    EXPECT_EQ(GetPackages().front().commit, m_second);
}

TEST_F(GitPackageTests, ANeededPackageIsDownloaded)
{
    ASSERT_NO_FATAL_FAILURE(WritePackage(m_shared / "Story", "Story", "1.0.0", std::format(R"(, "dependencies": [ {{ "name": "Quests", "version": "1.0.0", "url": "{}", "revision": "v1" }} ])", m_repository.generic_string())));
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "../Shared/Story")));
    ASSERT_EQ(GetPackages().size(), 2u);
    EXPECT_EQ(GetPackages().back().commit, m_first);
    EXPECT_TRUE(IsDownloadVersion("1.0.0"));
}

TEST_F(GitPackageTests, BadAddressesChangeNothing)
{
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, "Physics")));
    std::optional<std::string> before = Core::FileSystem::ReadText(m_project / "Packages.json");
    ExpectRefused(Installer::Add(m_project, (m_root / "Nowhere").string() + "#v1"), Editor::EditorText::GitDownloadFailed, {});
    ExpectRefused(Installer::Add(m_project, Address("v9")), Editor::EditorText::GitRevisionNotFound, { "v9" });
    for (const std::string& address : { Address("--force"), Address(""), std::string("--upload-pack=x#v1"), std::string("#v1") })
    {
        ExpectRefused(Installer::Add(m_project, address), Editor::EditorText::GitAddressInvalid, {});
    }
    EXPECT_EQ(Core::FileSystem::ReadText(m_project / "Packages.json"), before);
    EXPECT_FALSE(std::filesystem::exists(m_project / "Cache" / "Packages" / ".download"));
}

TEST_F(GitPackageTests, ReplacingADownloadNeverFollowsALink)
{
    std::filesystem::path elsewhere = m_root / "Elsewhere";
    ASSERT_TRUE(Core::FileSystem::WriteText(elsewhere / "Keep.txt", "keep"));
    std::filesystem::create_directories(GetDownload().parent_path());
    std::error_code error;
    std::filesystem::create_directory_symlink(elsewhere, GetDownload(), error);
    if (error)
    {
        GTEST_SKIP() << "Links cannot be created here";
    }
    ASSERT_TRUE(Tests::Succeeded(Installer::Add(m_project, Address("v1"))));
    EXPECT_FALSE(std::filesystem::is_symlink(GetDownload()));
    EXPECT_TRUE(IsDownloadVersion("1.0.0"));
    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(elsewhere), std::filesystem::directory_iterator()), 1);

    for (const char* name : { "..", "../Elsewhere", ".", "" })
    {
        EXPECT_FALSE(Editor::GitPackages::Remove(m_project, name)) << name;
    }
    std::filesystem::remove_all(m_project / "Cache");
    std::filesystem::create_directory_symlink(elsewhere, m_project / "Cache");
    ASSERT_TRUE(Core::FileSystem::WriteText(elsewhere / "Packages" / "Quests" / "Keep.txt", "keep"));
    ExpectRefused(Installer::Add(m_project, Address("v1")), Editor::EditorText::PackageFolderUnsafe, {});
    EXPECT_TRUE(std::filesystem::exists(elsewhere / "Packages" / "Quests" / "Keep.txt"));
}
