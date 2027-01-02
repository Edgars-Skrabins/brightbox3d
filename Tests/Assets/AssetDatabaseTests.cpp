#include "Assets/AssetDatabase.h"
#include "Assets/JsonAsset.h"
#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "UI/UIAssets.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <barrier>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace DeimosForge;
using namespace DeimosForge::Assets;

namespace
{
    class AssetProject
    {
    public:
        AssetProject()
        {
            m_root = Tests::MakeTempDirectory("AssetProject");
            std::filesystem::create_directories(Assets());
        }

        ~AssetProject()
        {
            AssetDatabase::Get().Close();
            std::error_code error;
            std::filesystem::remove_all(m_root, error);
        }

        bool Open() const { return AssetDatabase::Get().Open(m_root); }
        std::filesystem::path Assets() const { return m_root / AssetDatabase::AssetsFolder; }

        bool Write(const std::string& relativePath, const std::string& text) const
        {
            std::filesystem::path path = Assets() / relativePath;
            std::filesystem::create_directories(path.parent_path());
            return Core::FileSystem::WriteText(path, text);
        }

        Core::Guid GuidOf(const std::string& relativePath) const
        {
            const AssetRecord* record = AssetDatabase::Get().FindRecordByPath(relativePath);
            return record ? record->guid : Core::Guid{};
        }

    private:
        std::filesystem::path m_root;
    };

    size_t CountFiles(const std::filesystem::path& folder)
    {
        std::filesystem::recursive_directory_iterator files(folder);
        return static_cast<size_t>(std::count_if(begin(files), end(files), [](const std::filesystem::directory_entry& entry) { return entry.is_regular_file(); }));
    }

    bool Contains(const std::vector<Core::Guid>& guids, const Core::Guid& guid)
    {
        return std::find(guids.begin(), guids.end(), guid) != guids.end();
    }
}

TEST(AssetDatabaseTests, IgnoresMetaTempAndHiddenFiles)
{
    EXPECT_TRUE(AssetDatabase::IsIgnoredPath("Styles/Main.css.meta"));
    EXPECT_TRUE(AssetDatabase::IsIgnoredPath("Styles/Main.css.tmp"));
    EXPECT_TRUE(AssetDatabase::IsIgnoredPath("Styles/.DS_Store"));
    EXPECT_TRUE(AssetDatabase::IsIgnoredPath(".git"));
    EXPECT_FALSE(AssetDatabase::IsIgnoredPath("Styles/Main.css"));
    EXPECT_FALSE(AssetDatabase::IsIgnoredPath("Styles/meta.css"));

    AssetProject project;
    ASSERT_TRUE(project.Write("Styles/Main.css", "a {}"));
    ASSERT_TRUE(project.Write("Styles/Main.css.tmp", "a {}"));
    ASSERT_TRUE(project.Write(".hidden/Secret.css", "a {}"));
    ASSERT_TRUE(project.Open());

    EXPECT_TRUE(project.GuidOf("Styles/Main.css").IsValid());
    EXPECT_TRUE(project.GuidOf("Styles").IsValid());
    EXPECT_FALSE(project.GuidOf("Styles/Main.css.tmp").IsValid());
    EXPECT_FALSE(project.GuidOf(".hidden/Secret.css").IsValid());
    EXPECT_EQ(AssetDatabase::Get().GetRecords(AssetType::StyleSheet).size(), 1u);
    EXPECT_TRUE(std::filesystem::exists(project.Assets() / "Styles" / "Main.css.meta"));
    EXPECT_FALSE(std::filesystem::exists(project.Assets() / "Styles" / "Main.css.tmp.meta"));
    EXPECT_FALSE(std::filesystem::exists(project.Assets() / ".hidden" / "Secret.css.meta"));
}

TEST(AssetDatabaseTests, GuidsSurviveReopeningTheProject)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "a {}"));
    ASSERT_TRUE(project.Open());
    Core::Guid guid = project.GuidOf("Main.css");
    ASSERT_TRUE(guid.IsValid());

    AssetDatabase::Get().Close();
    EXPECT_FALSE(AssetDatabase::Get().IsOpen());
    ASSERT_TRUE(project.Open());
    EXPECT_EQ(project.GuidOf("Main.css"), guid);
    EXPECT_EQ(AssetDatabase::Get().FindRecord(guid)->type, AssetType::StyleSheet);
}

TEST(AssetDatabaseTests, MovedAssetKeepsGuidAndRefusesToOverwrite)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("A.css", "a {}"));
    ASSERT_TRUE(project.Write("B.css", "b {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid moved = project.GuidOf("A.css");
    Core::Guid other = project.GuidOf("B.css");

    ASSERT_TRUE(database.MoveAsset(moved, "Styles/Renamed.css"));
    EXPECT_EQ(database.FindRecord(moved)->path, "Styles/Renamed.css");
    EXPECT_EQ(database.FindRecordByPath("A.css"), nullptr);
    EXPECT_FALSE(std::filesystem::exists(project.Assets() / "A.css"));
    EXPECT_FALSE(std::filesystem::exists(project.Assets() / "A.css.meta"));
    EXPECT_TRUE(std::filesystem::exists(project.Assets() / "Styles" / "Renamed.css.meta"));

    EXPECT_FALSE(database.MoveAsset(moved, "B.css"));
    EXPECT_EQ(project.GuidOf("B.css"), other);
    EXPECT_FALSE(database.MoveAsset(Core::Guid::Generate(), "C.css"));

    database.Close();
    ASSERT_TRUE(project.Open());
    EXPECT_EQ(project.GuidOf("Styles/Renamed.css"), moved);
}

TEST(AssetDatabaseTests, CopiedMetaGetsNewGuidButExternalMovesKeepTheirs)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Original.css", "a {}"));
    ASSERT_TRUE(project.Write("Old/Child.css", "a {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid original = project.GuidOf("Original.css");
    Core::Guid folder = project.GuidOf("Old");
    Core::Guid child = project.GuidOf("Old/Child.css");

    std::filesystem::copy_file(project.Assets() / "Original.css", project.Assets() / "Copy.css");
    std::filesystem::copy_file(project.Assets() / "Original.css.meta", project.Assets() / "Copy.css.meta");
    std::filesystem::rename(project.Assets() / "Old", project.Assets() / "New");
    std::filesystem::rename(project.Assets() / "Old.meta", project.Assets() / "New.meta");
    database.Refresh();

    EXPECT_EQ(project.GuidOf("Original.css"), original);
    Core::Guid copy = project.GuidOf("Copy.css");
    EXPECT_TRUE(copy.IsValid());
    EXPECT_NE(copy, original);
    EXPECT_EQ(project.GuidOf("New"), folder);
    EXPECT_EQ(project.GuidOf("New/Child.css"), child);
    EXPECT_EQ(database.FindRecordByPath("Old/Child.css"), nullptr);
}

TEST(AssetDatabaseTests, FilesDeletedOnDiskDisappearFromTheDatabase)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Doomed.css", "a {}"));
    ASSERT_TRUE(project.Write("Folder/Inner.css", "a {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid file = project.GuidOf("Doomed.css");
    Core::Guid folder = project.GuidOf("Folder");
    Core::Guid inner = project.GuidOf("Folder/Inner.css");
    ASSERT_TRUE(database.LoadAsset(file));
    size_t cookedFiles = CountFiles(database.GetCookedDirectory());
    ASSERT_GT(cookedFiles, 0u);

    std::filesystem::remove(project.Assets() / "Doomed.css");
    std::filesystem::remove(project.Assets() / "Doomed.css.meta");
    std::filesystem::remove_all(project.Assets() / "Folder");
    std::filesystem::remove(project.Assets() / "Folder.meta");
    database.Refresh();

    EXPECT_EQ(database.FindRecord(file), nullptr);
    EXPECT_EQ(database.FindLoaded(file), nullptr);
    EXPECT_EQ(database.FindRecord(folder), nullptr);
    EXPECT_EQ(database.FindRecord(inner), nullptr);
    EXPECT_EQ(CountFiles(database.GetCookedDirectory()), cookedFiles - 1);
}

TEST(AssetDatabaseTests, MoveIsUndoneWhenTheMetaCannotFollow)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("A.css", "a {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid guid = project.GuidOf("A.css");
    std::filesystem::create_directories(project.Assets() / "B.css.meta" / "Blocker");

    EXPECT_FALSE(database.MoveAsset(guid, "B.css"));
    EXPECT_TRUE(std::filesystem::exists(project.Assets() / "A.css"));
    EXPECT_TRUE(std::filesystem::exists(project.Assets() / "A.css.meta"));
    EXPECT_FALSE(std::filesystem::exists(project.Assets() / "B.css"));
    database.Refresh();
    EXPECT_EQ(project.GuidOf("A.css"), guid);
}

TEST(AssetDatabaseTests, ConcurrentLoadsShareOneAsset)
{
    constexpr int AssetCount = 20;
    constexpr size_t ThreadCount = 8;
    AssetProject project;
    for (int index = 0; index < AssetCount; ++index)
    {
        ASSERT_TRUE(project.Write("Style" + std::to_string(index) + ".css", "a {}"));
    }
    ASSERT_TRUE(project.Open());
    for (int index = 0; index < AssetCount; ++index)
    {
        Core::Guid guid = project.GuidOf("Style" + std::to_string(index) + ".css");
        std::barrier start(static_cast<std::ptrdiff_t>(ThreadCount));
        std::vector<std::shared_ptr<Asset>> loaded(ThreadCount);
        std::vector<std::thread> threads;
        for (size_t thread = 0; thread < ThreadCount; ++thread)
        {
            threads.emplace_back([&, thread]
            {
                start.arrive_and_wait();
                if (Core::Result<std::shared_ptr<Asset>> asset = AssetDatabase::Get().LoadAsset(guid))
                {
                    loaded[thread] = *asset;
                }
            });
        }
        for (std::thread& thread : threads)
        {
            thread.join();
        }
        ASSERT_NE(loaded[0], nullptr);
        EXPECT_EQ(std::ranges::count(loaded, loaded[0]), static_cast<std::ptrdiff_t>(ThreadCount));
    }
}

TEST(AssetDatabaseTests, DuplicatedAssetsGetNumberedCopiesWithNewGuids)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Styles/Main.css", "a { color: red; }"));
    ASSERT_TRUE(project.Write("Styles/Nested/Inner.css", "b {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid original = project.GuidOf("Styles/Main.css");

    Core::Guid copy = database.DuplicateAsset(original);
    ASSERT_TRUE(copy.IsValid());
    EXPECT_NE(copy, original);
    EXPECT_EQ(database.FindRecord(copy)->path, "Styles/Main 1.css");
    EXPECT_EQ(Core::FileSystem::ReadText(project.Assets() / "Styles" / "Main 1.css"), "a { color: red; }");
    EXPECT_EQ(project.GuidOf("Styles/Main.css"), original);
    EXPECT_EQ(database.FindRecordByPath("Styles/Main 2.css"), nullptr);
    EXPECT_EQ(database.FindRecord(database.DuplicateAsset(original))->path, "Styles/Main 2.css");

    Core::Guid folder = project.GuidOf("Styles");
    Core::Guid folderCopy = database.DuplicateAsset(folder);
    ASSERT_TRUE(folderCopy.IsValid());
    EXPECT_EQ(database.FindRecord(folderCopy)->path, "Styles 1");
    Core::Guid innerCopy = project.GuidOf("Styles 1/Nested/Inner.css");
    Core::Guid mainCopy = project.GuidOf("Styles 1/Main.css");
    ASSERT_TRUE(innerCopy.IsValid());
    ASSERT_TRUE(mainCopy.IsValid());
    EXPECT_NE(innerCopy, project.GuidOf("Styles/Nested/Inner.css"));
    EXPECT_NE(mainCopy, original);
    EXPECT_NE(project.GuidOf("Styles 1/Nested"), project.GuidOf("Styles/Nested"));

    database.Close();
    ASSERT_TRUE(project.Open());
    EXPECT_EQ(project.GuidOf("Styles 1/Main.css"), mainCopy);
    EXPECT_EQ(project.GuidOf("Styles/Main.css"), original);
    EXPECT_FALSE(database.DuplicateAsset(Core::Guid::Generate()).IsValid());
}

TEST(AssetDatabaseTests, LoadFailuresCarryTypedErrors)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "a {}"));
    ASSERT_TRUE(project.Write("Broken.material", "{ not json"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();

    Core::Result<std::shared_ptr<Asset>> unset = database.LoadAsset(Core::Guid{});
    ASSERT_FALSE(unset);
    EXPECT_EQ(unset.GetError().GetId(), Core::EngineText::AssetNotSet);
    EXPECT_TRUE(IsAbsentAsset(unset.GetError()));

    Core::Guid unknown = Core::Guid::Generate();
    Core::Result<std::shared_ptr<Asset>> missing = database.LoadAsset(unknown);
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.GetError().GetId(), Core::EngineText::AssetNotFound);
    EXPECT_EQ(missing.GetError().GetArguments(), std::vector<std::string>{ unknown.ToString() });

    Core::Result<std::shared_ptr<JsonAsset>> wrongType = database.Load<JsonAsset>(project.GuidOf("Main.css"));
    ASSERT_FALSE(wrongType);
    EXPECT_EQ(wrongType.GetError().GetId(), Core::EngineText::AssetWrongType);
    EXPECT_FALSE(IsAbsentAsset(wrongType.GetError()));

    Core::Result<std::shared_ptr<Asset>> broken = database.LoadAsset(project.GuidOf("Broken.material"));
    ASSERT_FALSE(broken);
    EXPECT_EQ(broken.GetError().GetId(), Core::EngineText::AssetLoadFailed);
    EXPECT_EQ(broken.GetError().GetArguments().front(), "Broken.material");
    EXPECT_EQ(database.FindLoaded(project.GuidOf("Broken.material")), nullptr);
}

TEST(AssetDatabaseTests, RefreshBroadcastsExternalEditsAndDeletions)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Edited.css", "a {}"));
    ASSERT_TRUE(project.Write("Removed.css", "a {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid edited = project.GuidOf("Edited.css");
    Core::Guid removed = project.GuidOf("Removed.css");
    ASSERT_TRUE(Tests::Succeeded(database.LoadAsset(edited)));
    ASSERT_NE(database.FindLoaded(edited), nullptr);

    std::vector<Core::Guid> changedEvents;
    std::vector<Core::Guid> removedEvents;
    int refreshes = 0;
    Core::EventHandle changedHandle = database.OnAssetChanged.Subscribe([&](const Core::Guid& guid) { changedEvents.push_back(guid); });
    Core::EventHandle removedHandle = database.OnAssetRemoved.Subscribe([&](const Core::Guid& guid) { removedEvents.push_back(guid); });
    Core::EventHandle refreshedHandle = database.OnRefreshed.Subscribe([&]() { ++refreshes; });
    uint64_t revision = database.GetRevision();

    ASSERT_TRUE(project.Write("Edited.css", "a { color: red; }"));
    std::filesystem::remove(project.Assets() / "Removed.css");
    database.Refresh();

    database.OnAssetChanged.Unsubscribe(changedHandle);
    database.OnAssetRemoved.Unsubscribe(removedHandle);
    database.OnRefreshed.Unsubscribe(refreshedHandle);

    EXPECT_TRUE(Contains(changedEvents, edited));
    EXPECT_FALSE(Contains(changedEvents, removed));
    EXPECT_TRUE(Contains(removedEvents, removed));
    EXPECT_EQ(refreshes, 1);
    EXPECT_GT(database.GetRevision(), revision);
    EXPECT_EQ(database.FindLoaded(edited), nullptr);
    EXPECT_EQ(database.FindRecord(removed), nullptr);
}

TEST(AssetDatabaseTests, UniquePathsNumberCollisionsBeforeTheExtension)
{
    AssetProject project;
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    EXPECT_EQ(database.MakeUniquePath("Item.css"), "Item.css");

    ASSERT_TRUE(project.Write("Item.css", "a {}"));
    EXPECT_EQ(database.MakeUniquePath("Item.css"), "Item 1.css");
    ASSERT_TRUE(project.Write("Item 1.css", "a {}"));
    EXPECT_EQ(database.MakeUniquePath("Item.css"), "Item 2.css");

    ASSERT_TRUE(project.Write("UI/Hud.screen.xml", "<screen/>"));
    EXPECT_EQ(database.MakeUniquePath("UI/Hud.screen.xml"), "UI/Hud 1.screen.xml");
}

TEST(AssetDatabaseTests, ReferencesResolveFromGuidsAndPaths)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Styles/Main.css", "a {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid guid = project.GuidOf("Styles/Main.css");
    ASSERT_TRUE(guid.IsValid());

    EXPECT_EQ(database.ResolveReference(guid.ToString()), guid);
    EXPECT_EQ(database.ResolveReference("Styles/Main.css"), guid);
    EXPECT_EQ(database.ResolveReference("Assets/Styles/Main.css"), guid);
    EXPECT_FALSE(database.ResolveReference("Styles/Missing.css").IsValid());
    EXPECT_FALSE(database.ResolveReference("").IsValid());
}

TEST(AssetDatabaseTests, DamagedMetaIsKeptAndRecoversItsGuid)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "a {}"));
    ASSERT_TRUE(project.Open());
    Core::Guid guid = project.GuidOf("Main.css");
    std::filesystem::path metaPath = project.Assets() / "Main.css.meta";
    std::optional<std::string> original = Core::FileSystem::ReadText(metaPath);
    ASSERT_TRUE(original);

    for (const std::string& damaged : { std::string("<<<<<<< HEAD\n") + *original, std::string("{}"), std::string() })
    {
        ASSERT_TRUE(Core::FileSystem::WriteText(metaPath, damaged));
        AssetDatabase::Get().Refresh();
        EXPECT_FALSE(project.GuidOf("Main.css").IsValid());
        EXPECT_EQ(Core::FileSystem::ReadText(metaPath), damaged);
        ASSERT_TRUE(Core::FileSystem::WriteText(metaPath, *original));
        AssetDatabase::Get().Refresh();
        EXPECT_EQ(project.GuidOf("Main.css"), guid);
    }
}

TEST(AssetDatabaseTests, ACopyMadeWhileTheProjectWasClosedGetsItsOwnGuid)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Zebra.css", "a {}"));
    ASSERT_TRUE(project.Write("Styles/Moved.css", "b {}"));
    ASSERT_TRUE(project.Open());
    Core::Guid original = project.GuidOf("Zebra.css");
    Core::Guid moved = project.GuidOf("Styles/Moved.css");
    AssetDatabase::Get().Close();

    std::filesystem::copy_file(project.Assets() / "Zebra.css", project.Assets() / "Apple.css");
    std::filesystem::copy_file(project.Assets() / "Zebra.css.meta", project.Assets() / "Apple.css.meta");
    std::filesystem::rename(project.Assets() / "Styles/Moved.css", project.Assets() / "Moved.css");
    std::filesystem::rename(project.Assets() / "Styles/Moved.css.meta", project.Assets() / "Moved.css.meta");
    ASSERT_TRUE(project.Open());
    EXPECT_EQ(project.GuidOf("Zebra.css"), original);
    EXPECT_EQ(project.GuidOf("Moved.css"), moved);
    Core::Guid copy = project.GuidOf("Apple.css");
    EXPECT_TRUE(copy.IsValid());
    EXPECT_NE(copy, original);

    AssetDatabase::Get().Close();
    ASSERT_TRUE(project.Open());
    EXPECT_EQ(project.GuidOf("Zebra.css"), original);
    EXPECT_EQ(project.GuidOf("Apple.css"), copy);
}

TEST(AssetDatabaseTests, RenamesMayChangeOnlyTheCaseAndKeepTheGuid)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("styles/main.css", "a {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid asset = project.GuidOf("styles/main.css");
    Core::Guid folder = project.GuidOf("styles");
    ASSERT_TRUE(database.MoveAsset(asset, "styles/Main.css"));
    ASSERT_TRUE(database.MoveAsset(folder, "Styles"));
    EXPECT_TRUE(database.MoveAsset(folder, "Styles"));
    EXPECT_EQ(project.GuidOf("Styles"), folder);
    EXPECT_EQ(project.GuidOf("Styles/Main.css"), asset);
    EXPECT_EQ(std::filesystem::directory_iterator(project.Assets() / "Styles")->path().filename().string().substr(0, 4), "Main");
    database.Close();
    ASSERT_TRUE(project.Open());
    EXPECT_EQ(project.GuidOf("Styles/Main.css"), asset);
}

TEST(AssetDatabaseTests, SwappedAndReplacedAssetsAreFoundByPath)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("First.css", "a {}"));
    ASSERT_TRUE(project.Write("Second.css", "b {}"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    Core::Guid first = project.GuidOf("First.css");
    Core::Guid second = project.GuidOf("Second.css");
    auto rename = [&](const std::string& from, const std::string& to)
    {
        std::filesystem::rename(project.Assets() / from, project.Assets() / to);
        std::filesystem::rename(database.MetaPathFor(project.Assets() / from), database.MetaPathFor(project.Assets() / to));
    };

    rename("First.css", "Other.css");
    rename("Second.css", "First.css");
    rename("Other.css", "Second.css");
    database.Refresh();
    EXPECT_EQ(project.GuidOf("First.css"), second);
    EXPECT_EQ(project.GuidOf("Second.css"), first);

    std::filesystem::remove(project.Assets() / "Second.css");
    std::filesystem::remove(database.MetaPathFor(project.Assets() / "Second.css"));
    rename("First.css", "Second.css");
    database.Refresh();
    EXPECT_EQ(project.GuidOf("Second.css"), second);
    EXPECT_EQ(database.FindRecord(first), nullptr);
    EXPECT_EQ(database.FindRecordByPath("First.css"), nullptr);
}

TEST(AssetDatabaseTests, AssetsCannotBeMovedOutOfTheProject)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "a {}"));
    ASSERT_TRUE(project.Open());
    Core::Guid asset = project.GuidOf("Main.css");
    std::filesystem::path outside = project.Assets().parent_path() / "Escaped.css";
    for (const std::string& target : { std::string("../Escaped.css"), std::string("Styles/../../Escaped.css"), outside.string(), std::string(), std::string(".") })
    {
        EXPECT_FALSE(AssetDatabase::Get().MoveAsset(asset, target)) << target;
    }
    EXPECT_FALSE(std::filesystem::exists(outside));
    EXPECT_EQ(project.GuidOf("Main.css"), asset);
}

namespace
{
    class ChangesItsSourceWhileLoading : public TextAssetImporter
    {
    public:
        Core::Result<std::shared_ptr<Asset>> Load(const AssetRecord& record, const uint8_t* data, size_t size) override
        {
            ++loads;
            if (loads == 1)
            {
                EXPECT_TRUE(AssetDatabase::Get().WriteSourceFile(record.guid, "new"));
            }
            return TextAssetImporter::Load(record, data, size);
        }

        int loads = 0;
    };
}

TEST(AssetDatabaseTests, AnAssetChangedDuringItsLoadIsLoadedAgain)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "old"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    auto importer = std::make_shared<ChangesItsSourceWhileLoading>();
    database.RegisterImporter(AssetType::StyleSheet, importer, DEIMOS_MODULE_NAME);
    auto loaded = database.Load<TextAsset>(project.GuidOf("Main.css"));
    UI::RegisterUIAssets();
    ASSERT_TRUE(Tests::Succeeded(loaded));
    EXPECT_EQ(importer->loads, 2);
    EXPECT_EQ((*loaded)->GetText(), "new");
}

namespace
{
    class AcceptsOnlyGoodFiles : public TextAssetImporter
    {
    public:
        Core::Result<std::vector<uint8_t>> Cook(const AssetRecord& record, const std::filesystem::path& source, const Reflection::EngineObject* settings) override
        {
            ++cooks;
            if (Core::FileSystem::ReadText(source) != "good")
            {
                return Core::Error(Core::EngineText::CannotReadFile);
            }
            return TextAssetImporter::Cook(record, source, settings);
        }

        int cooks = 0;
    };
}

TEST(AssetDatabaseTests, AFailedImportIsRepeatedOnlyAfterAChange)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "bad"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    auto importer = std::make_shared<AcceptsOnlyGoodFiles>();
    database.RegisterImporter(AssetType::StyleSheet, importer, DEIMOS_MODULE_NAME);
    Core::Guid main = project.GuidOf("Main.css");
    std::filesystem::path file = project.Assets() / "Main.css";
    std::filesystem::path meta = database.MetaPathFor(file);
    auto expectOneImport = [&](const std::string& reason)
    {
        int before = importer->cooks;
        Core::Result<std::shared_ptr<Asset>> first = database.LoadAsset(main);
        Core::Result<std::shared_ptr<Asset>> second = database.LoadAsset(main);
        EXPECT_EQ(importer->cooks, before + 1) << reason;
        ASSERT_FALSE(first) << reason;
        ASSERT_FALSE(second) << reason;
        EXPECT_EQ(first.GetError().GetText(), second.GetError().GetText()) << reason;
    };
    expectOneImport("first use");

    ASSERT_TRUE(project.Write("Main.css", "still bad"));
    database.Refresh();
    expectOneImport("changed file");

    ASSERT_TRUE(Core::FileSystem::WriteText(meta, *Core::FileSystem::ReadText(meta) + "\n"));
    database.Refresh();
    expectOneImport("changed import settings");

    std::filesystem::path away = project.Assets().parent_path() / "Away";
    std::filesystem::rename(file, away);
    database.Refresh();
    std::filesystem::rename(away, file);
    database.Refresh();
    main = project.GuidOf("Main.css");
    expectOneImport("returned file");

    ASSERT_TRUE(project.Write("Main.css", "good"));
    database.Refresh();
    EXPECT_TRUE(Tests::Succeeded(database.LoadAsset(main)));
    UI::RegisterUIAssets();
}

namespace
{
    class LoadsOnlyGoodData : public TextAssetImporter
    {
    public:
        Core::Result<std::vector<uint8_t>> Cook(const AssetRecord& record, const std::filesystem::path& source, const Reflection::EngineObject* settings) override
        {
            ++cooks;
            return TextAssetImporter::Cook(record, source, settings);
        }

        Core::Result<std::shared_ptr<Asset>> Load(const AssetRecord& record, const uint8_t* data, size_t size) override
        {
            if (std::string(data, data + size) != "good")
            {
                return Core::Error(Core::EngineText::CannotReadFile);
            }
            return TextAssetImporter::Load(record, data, size);
        }

        int cooks = 0;
    };
}

TEST(AssetDatabaseTests, ADamagedCookedFileIsCookedOnceMore)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "good"));
    ASSERT_TRUE(project.Write("Bad.css", "bad"));
    ASSERT_TRUE(project.Open());
    AssetDatabase& database = AssetDatabase::Get();
    auto importer = std::make_shared<LoadsOnlyGoodData>();
    database.RegisterImporter(AssetType::StyleSheet, importer, DEIMOS_MODULE_NAME);
    Core::Guid main = project.GuidOf("Main.css");
    Core::Guid bad = project.GuidOf("Bad.css");
    ASSERT_TRUE(Tests::Succeeded(database.LoadAsset(main)));
    EXPECT_FALSE(database.LoadAsset(bad));
    EXPECT_EQ(importer->cooks, 2) << "data that was just cooked is not cooked again";

    std::filesystem::path cooked = database.GetCookedDirectory() / (main.ToString() + AssetDatabase::CookedExtension);
    database.Close();
    std::filesystem::resize_file(cooked, std::filesystem::file_size(cooked) - 1);
    ASSERT_TRUE(project.Open());
    importer->cooks = 0;
    EXPECT_TRUE(Tests::Succeeded(database.LoadAsset(main)));
    EXPECT_EQ(importer->cooks, 1);
    database.Unload(main);
    EXPECT_TRUE(Tests::Succeeded(database.LoadAsset(main)));
    EXPECT_EQ(importer->cooks, 1) << "the file on disk is whole again";

    EXPECT_FALSE(database.LoadAsset(bad));
    EXPECT_FALSE(database.LoadAsset(bad));
    EXPECT_EQ(importer->cooks, 2);
    UI::RegisterUIAssets();
}

TEST(AssetDatabaseTests, AssetsThatAppearAreAnnouncedOnce)
{
    AssetProject project;
    ASSERT_TRUE(project.Write("Main.css", "a {}"));
    AssetDatabase& database = AssetDatabase::Get();
    std::vector<Core::Guid> events;
    Core::EventHandle handle = database.OnAssetChanged.Subscribe([&](const Core::Guid& guid) { events.push_back(guid); });
    ASSERT_TRUE(project.Open());
    EXPECT_TRUE(events.empty());
    Core::Guid main = project.GuidOf("Main.css");

    std::filesystem::path file = project.Assets() / "Main.css";
    std::filesystem::path meta = database.MetaPathFor(file);
    std::filesystem::path away = project.Assets().parent_path();
    std::filesystem::rename(file, away / "Main.css");
    std::filesystem::rename(meta, away / "Main.css.meta");
    database.Refresh();
    EXPECT_TRUE(events.empty());
    std::filesystem::rename(away / "Main.css.meta", meta);
    std::filesystem::rename(away / "Main.css", file);
    ASSERT_TRUE(project.Write("New.css", "a {}"));
    database.Refresh();
    EXPECT_EQ(events.size(), 2u);
    EXPECT_TRUE(Contains(events, main));
    EXPECT_TRUE(Contains(events, project.GuidOf("New.css")));
    events.clear();
    database.Refresh();
    EXPECT_TRUE(events.empty());
    database.OnAssetChanged.Unsubscribe(handle);
}
