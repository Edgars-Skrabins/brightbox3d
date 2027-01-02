#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Version.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/PackageCheck.h"

#include <gtest/gtest.h>

#include <format>

using namespace DeimosForge;
using namespace DeimosForge::Runtime;
using PackageCheck::LoadedPackage;

namespace
{
    constexpr const char* Commit = "9c1f0c6b0f3c5f5e8f7a1d2b3c4d5e6f70819203";

    class PackageFileTests : public ::testing::Test
    {
    protected:
        void WriteManifest(const std::string& text) const { ASSERT_TRUE(Core::FileSystem::WriteText(m_root / "Package.json", text)); }
        void WriteList(const std::string& packages) const { ASSERT_TRUE(Core::FileSystem::WriteText(m_root / "Packages.json", "{ \"version\": 1, \"packages\": " + packages + " }")); }

        std::filesystem::path m_root = Tests::MakeTempDirectory("Packages");
    };

    LoadedPackage MakePackage(const std::string& name, const std::string& version, std::vector<PackageDependency> dependencies = {})
    {
        return {
            { .name = name, .source = PackageSource::Folder, .path = "../" + name, .version = version },
            { .name = name, .version = version, .engine = std::format("{}.{}", Core::Version::Engine().major, Core::Version::Engine().minor), .dependencies = std::move(dependencies) }
        };
    }

    void ExpectOneError(const std::vector<LoadedPackage>& packages, Core::EngineText id, const std::vector<std::string>& named)
    {
        std::vector<Core::Error> errors = PackageCheck::Check(packages);
        ASSERT_EQ(errors.size(), 1u);
        EXPECT_EQ(errors.front().GetId(), id);
        for (const std::string& name : named)
        {
            EXPECT_NE(errors.front().GetText().find("'" + name + "'"), std::string::npos) << errors.front().GetText();
        }
    }
}

TEST_F(PackageFileTests, TheProjectListKeepsEveryField)
{
    ProjectPackages packages({
        { .name = "Physics" },
        { .name = "Sprites", .features = { "Tilemaps" } },
        { .name = "Dialogue", .source = PackageSource::Folder, .path = "../Shared/Dialogue", .version = "1.2.0" },
        { .name = "Quests", .source = PackageSource::Git, .features = { "Journal" }, .url = "https://example.com/quests.git", .commit = Commit, .version = "2.0.1" }
    });
    ASSERT_TRUE(Tests::Succeeded(packages.Save(m_root)));
    Core::Result<ProjectPackages> loaded = ProjectPackages::Load(m_root);
    ASSERT_TRUE(Tests::Succeeded(loaded));
    EXPECT_EQ(loaded->GetAll(), packages.GetAll());
}

TEST_F(PackageFileTests, AManifestIsReadWhole)
{
    WriteManifest(R"({
        "name": "Quests", "version": "2.0.1", "engine": "0.3", "description": "Quest log",
        "dependencies": [ { "name": "UI" }, { "name": "Dialogue", "version": "1.2.0", "url": "https://example.com/dialogue.git", "revision": "v1.2.0" } ],
        "features": [ { "name": "Journal", "description": "Journal screen", "dependencies": [ { "name": "Sprites" } ] } ]
    })");
    Core::Result<PackageManifest> manifest = PackageManifest::Load(m_root);
    ASSERT_TRUE(Tests::Succeeded(manifest));
    EXPECT_EQ(manifest->name, "Quests");
    EXPECT_EQ(manifest->version, "2.0.1");
    EXPECT_EQ(manifest->engine, "0.3");
    EXPECT_EQ(manifest->description, "Quest log");
    ASSERT_EQ(manifest->dependencies.size(), 2u);
    EXPECT_EQ(manifest->dependencies[0].name, "UI");
    EXPECT_EQ(manifest->dependencies[1].version, "1.2.0");
    EXPECT_EQ(manifest->dependencies[1].url, "https://example.com/dialogue.git");
    EXPECT_EQ(manifest->dependencies[1].revision, "v1.2.0");
    const PackageFeature* journal = manifest->FindFeature("Journal");
    ASSERT_NE(journal, nullptr);
    EXPECT_EQ(journal->description, "Journal screen");
    ASSERT_EQ(journal->dependencies.size(), 1u);
    EXPECT_EQ(journal->dependencies[0].name, "Sprites");
}

TEST_F(PackageFileTests, DamagedOrUnsafeManifestsAreRefused)
{
    for (const char* text : {
        "", "[]", "null", "{ \"name\": 3 }",
        R"({ "name": "../Quests" })",
        R"({ "name": "Quests", "version": "two" })",
        R"({ "name": "Quests", "features": "Journal" })",
        R"({ "name": "Quests", "features": [ "Journal" ] })",
        R"({ "name": "Quests", "features": [ { "name": "../Journal" } ] })",
        R"({ "name": "Quests", "dependencies": { "name": "UI" } })",
        R"({ "name": "Quests", "dependencies": [ { "name": "../UI" } ] })",
        R"({ "name": "Quests", "features": [ { "name": "Journal", "dependencies": [ { "name": "../UI" } ] } ] })",
        R"({ "name": "Quests", "dependencies": [ { "name": "Dialogue", "url": "--upload-pack=x", "revision": "v1" } ] })",
        R"({ "name": "Quests", "dependencies": [ { "name": "Dialogue", "url": "https://example.com/d.git", "revision": "-x" } ] })" })
    {
        WriteManifest(text);
        Core::Result<PackageManifest> manifest = PackageManifest::Load(m_root);
        ASSERT_FALSE(manifest) << text;
        EXPECT_NE(manifest.GetError().GetText().find("Package.json"), std::string::npos) << manifest.GetError().GetText();
    }
}

TEST_F(PackageFileTests, DamagedOrUnsafeListsAreRefused)
{
    for (const char* text : {
        "3", "[ 3 ]", "[ {} ]",
        R"([ { "name": "../Physics", "source": "Engine" } ])",
        R"([ { "name": "Physics", "source": "Cloud" } ])",
        R"([ { "name": "Sprites", "source": "Engine", "features": "Tilemaps" } ])",
        R"([ { "name": "Sprites", "source": "Engine", "features": [ "../Tilemaps" ] } ])",
        R"([ { "name": "Sprites", "source": "Engine", "features": [ 3 ] } ])",
        R"([ { "name": "Dialogue", "source": "Folder", "version": "1.0.0" } ])",
        R"([ { "name": "Dialogue", "source": "Folder", "path": "../Dialogue" } ])",
        R"([ { "name": "Quests", "source": "Git", "url": "-x", "commit": "9c1f0c6b0f3c5f5e8f7a1d2b3c4d5e6f70819203", "version": "1.0.0" } ])",
        R"([ { "name": "Quests", "source": "Git", "url": "https://example.com/q.git", "commit": "--force", "version": "1.0.0" } ])" })
    {
        WriteList(text);
        Core::Result<ProjectPackages> packages = ProjectPackages::Load(m_root);
        ASSERT_FALSE(packages) << text;
        EXPECT_NE(packages.GetError().GetText().find("Packages.json"), std::string::npos) << packages.GetError().GetText();
    }
    ASSERT_TRUE(Core::FileSystem::WriteText(m_root / "Packages.json", "{ \"version\": 1, \"pack"));
    EXPECT_FALSE(ProjectPackages::Load(m_root));
    ASSERT_TRUE(Core::FileSystem::WriteText(m_root / "Packages.json", "{ \"version\": 2, \"packages\": [] }"));
    EXPECT_FALSE(ProjectPackages::Load(m_root));
}

TEST_F(PackageFileTests, TheEngineHasItsFourModules)
{
    EXPECT_TRUE(PackageCheck::CheckProject(m_root, EnginePackages::AllPackages()).empty());
    EXPECT_TRUE(EnginePackages::GetMissingModules(EnginePackages::AllPackages()).empty());
    std::map<std::string, std::string> missing = EnginePackages::GetMissingModules(ProjectPackages({ { .name = "Sprites" } }));
    EXPECT_EQ(missing, (std::map<std::string, std::string>{ { "DeimosPhysics", "Physics" }, { "DeimosTilemaps", "Sprites/Tilemaps" }, { "DeimosUI", "UI" } }));

    std::vector<Core::Error> errors = PackageCheck::CheckProject(m_root, ProjectPackages({ { .name = "Networking" } }));
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors.front().GetId(), Core::EngineText::PackageUnknown);
}

TEST(PackageCheckTests, AListThatFitsHasNoErrors)
{
    EXPECT_TRUE(PackageCheck::Check({ MakePackage("Dialogue", "1.3.0"), MakePackage("Quests", "2.0.1", { { .name = "Dialogue", .version = "1.2.0" } }) }).empty());
}

TEST(PackageCheckTests, NamesMustBeFreeAndMatch)
{
    ExpectOneError({ MakePackage("Dialogue", "1.0.0"), MakePackage("dialogue", "1.0.0") }, Core::EngineText::PackageListedTwice, { "dialogue" });
    ExpectOneError({ MakePackage("Physics", "1.0.0") }, Core::EngineText::PackageNameTaken, { "Physics" });
    LoadedPackage renamed = MakePackage("Dialogue", "1.0.0");
    renamed.manifest.name = "Talking";
    ExpectOneError({ renamed }, Core::EngineText::PackageNameDiffers, { "Dialogue", "Talking" });
    LoadedPackage featured = MakePackage("Dialogue", "1.0.0");
    featured.package.features = { "Voices" };
    ExpectOneError({ featured }, Core::EngineText::PackageFeatureUnknown, { "Dialogue", "Voices" });
}

TEST(PackageCheckTests, NeededPackagesMustBeThereInAFittingVersion)
{
    LoadedPackage quests = MakePackage("Quests", "2.0.1", { { .name = "Dialogue", .version = "1.2.0" } });
    ExpectOneError({ quests }, Core::EngineText::PackageNeeded, { "Quests", "Dialogue" });
    ExpectOneError({ quests, MakePackage("Dialogue", "1.1.9") }, Core::EngineText::PackageVersionNeeded, { "Quests", "Dialogue" });
    ExpectOneError({ quests, MakePackage("Dialogue", "2.0.0") }, Core::EngineText::PackageVersionNeeded, { "Quests", "Dialogue" });
    ExpectOneError({ quests, MakePackage("Shops", "1.0.0", { { .name = "Dialogue", .version = "2.0.0" } }), MakePackage("Dialogue", "1.2.0") }, Core::EngineText::PackageConflict, { "Quests", "Shops", "Dialogue" });
}

TEST(PackageCheckTests, AFeatureNeedsItsPackagesOnlyWhenItIsOn)
{
    LoadedPackage quests = MakePackage("Quests", "1.0.0");
    quests.manifest.features = { { .name = "Journal", .dependencies = { { .name = "UI" } } } };
    EXPECT_TRUE(PackageCheck::Check({ quests }).empty());
    quests.package.features = { "Journal" };
    ExpectOneError({ quests }, Core::EngineText::PackageNeeded, { "Quests", "UI" });
}

TEST(PackageCheckTests, TheEngineVersionMustMatch)
{
    LoadedPackage package = MakePackage("Dialogue", "1.0.0");
    for (const char* engine : { "", "0.1", "9.0" })
    {
        package.manifest.engine = engine;
        ExpectOneError({ package }, Core::EngineText::PackageEngineVersion, { "Dialogue" });
    }
}
