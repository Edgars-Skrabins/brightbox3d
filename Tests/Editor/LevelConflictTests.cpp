#include "Assets/AssetDatabase.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Editor/ProjectFixture.h"
#include "LevelConflictDialog.h"
#include "PlaySession.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

using namespace DeimosForge;
using DeimosForge::Editor::LevelConflictResponse;
using DeimosForge::Editor::LevelVersion;
using DeimosForge::Level::LevelObject;

namespace
{
    class LevelConflictTests : public Tests::ProjectFixture
    {
    protected:
        static std::filesystem::path FileOf(const Core::Guid& asset)
        {
            Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
            return database.GetAbsolutePath(*database.FindRecord(asset));
        }

        static void RenameOutside(const std::filesystem::path& file, const std::string& from, const std::string& to)
        {
            std::string text = *Core::FileSystem::ReadText(file);
            size_t position = text.find(from);
            ASSERT_NE(position, std::string::npos);
            ASSERT_TRUE(Core::FileSystem::WriteText(file, text.replace(position, from.size(), to)));
        }

        void RefreshAndUpdate(LevelConflictResponse response = LevelConflictResponse::Ask)
        {
            Assets::AssetDatabase::Get().Refresh();
            m_dialog.Update(m_context, response);
        }

        void CreateUnsavedObject(const std::string& name) { m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), name); }
        bool HasObject(const std::string& name) { return m_levels.GetEditLevel()->FindObjectByName(name) != nullptr; }
        std::filesystem::path CollectionFile() { return FileOf(m_levels.GetEditLevel()->GetDefaultCollection()->GetAsset()); }
        std::filesystem::path LevelFile() { return FileOf(m_levels.GetEditLevel()->GetAsset()); }

        Editor::LevelService& m_levels = m_context.GetLevelService();
        Editor::LevelConflictDialog m_dialog;
    };
}

TEST_F(LevelConflictTests, ASaveNeverOverwritesAnOutsideChange)
{
    std::filesystem::path file = CollectionFile();
    RenameOutside(file, "Ground", "Meadow");
    std::string changed = *Core::FileSystem::ReadText(file);
    EXPECT_FALSE(m_levels.SaveLevel());
    EXPECT_EQ(Core::FileSystem::ReadText(file), changed);

    CreateUnsavedObject("Mine");
    EXPECT_FALSE(m_levels.SaveLevel());
    EXPECT_EQ(Core::FileSystem::ReadText(file), changed);
    EXPECT_TRUE(m_levels.IsDirty());
    m_dialog.Update(m_context, LevelConflictResponse::Ask);
    EXPECT_TRUE(m_dialog.IsAsking());
}

TEST_F(LevelConflictTests, AnOutsideChangeIsLoadedWhenNothingIsUnsaved)
{
    RenameOutside(CollectionFile(), "Ground", "Meadow");
    RefreshAndUpdate();
    EXPECT_FALSE(m_dialog.IsAsking());
    EXPECT_TRUE(HasObject("Meadow"));
    EXPECT_FALSE(HasObject("Ground"));
    CreateUnsavedObject("Later");
    EXPECT_TRUE(m_levels.SaveLevel());
}

TEST_F(LevelConflictTests, TheEditorsOwnSaveIsNotAnOutsideChange)
{
    CreateUnsavedObject("Mine");
    ASSERT_TRUE(m_levels.SaveLevel());
    const Level::Level* level = m_levels.GetEditLevel();
    uint64_t revision = m_levels.GetLevelRevision();
    RefreshAndUpdate();
    EXPECT_EQ(m_levels.GetEditLevel(), level);
    EXPECT_EQ(m_levels.GetLevelRevision(), revision);
}

TEST_F(LevelConflictTests, LoadingFromDiskDropsTheUnsavedChanges)
{
    std::filesystem::path file = CollectionFile();
    CreateUnsavedObject("Mine");
    RenameOutside(file, "Ground", "Meadow");
    std::string changed = *Core::FileSystem::ReadText(file);
    RefreshAndUpdate();
    ASSERT_TRUE(m_dialog.IsAsking());
    EXPECT_TRUE(HasObject("Mine"));
    EXPECT_EQ(Core::FileSystem::ReadText(file), changed);

    m_dialog.Choose(m_context, LevelVersion::Disk);
    EXPECT_FALSE(m_dialog.IsAsking());
    EXPECT_FALSE(HasObject("Mine"));
    EXPECT_TRUE(HasObject("Meadow"));
    EXPECT_FALSE(m_levels.HasUnsavedChanges());
}

TEST_F(LevelConflictTests, KeepingTheEditedLevelReplacesTheChangedFilesAtTheNextSave)
{
    Core::Guid asset = m_levels.GetEditLevel()->GetAsset();
    Level::LevelCollection* cave = m_context.GetCollectionEditService().Create();
    ASSERT_TRUE(m_levels.SaveLevel());
    std::filesystem::path main = CollectionFile();
    m_levels.SetActiveCollection(cave);
    CreateUnsavedObject("Mine");
    RenameOutside(main, "Ground", "Meadow");
    std::string changed = *Core::FileSystem::ReadText(main);
    RefreshAndUpdate();
    ASSERT_TRUE(m_dialog.IsAsking());

    m_dialog.Choose(m_context, LevelVersion::Editor);
    EXPECT_EQ(Core::FileSystem::ReadText(main), changed);
    ASSERT_TRUE(m_levels.SaveLevel());
    ASSERT_TRUE(m_levels.OpenLevel(asset));
    EXPECT_TRUE(HasObject("Mine"));
    EXPECT_TRUE(HasObject("Ground"));
    EXPECT_FALSE(HasObject("Meadow"));
}

TEST_F(LevelConflictTests, ASaveWritesOnlyCollectionsWithUnsavedChanges)
{
    std::filesystem::path main = CollectionFile();
    std::string formatted = *Core::FileSystem::ReadText(main) + "\n";
    ASSERT_TRUE(Core::FileSystem::WriteText(main, formatted));
    RefreshAndUpdate();
    m_levels.SetActiveCollection(m_context.GetCollectionEditService().Create());
    m_levels.GetEditLevel()->GetDefaultCollection()->SetDirty(false);
    CreateUnsavedObject("Mine");
    ASSERT_TRUE(m_levels.SaveLevel());
    EXPECT_EQ(Core::FileSystem::ReadText(main), formatted);
}

TEST_F(LevelConflictTests, TheLevelIsLeftAloneDuringPlayModeAndObjectEditing)
{
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*m_levels.GetEditLevel()->FindObjectByName("Ground"), "");
    ASSERT_TRUE(m_levels.SaveLevel());
    Editor::PlaySession session(m_context);
    m_levels.SetPlaySession(&session);
    ASSERT_TRUE(session.Start());
    RenameOutside(CollectionFile(), "Directional Light", "Moon");
    RefreshAndUpdate();
    EXPECT_FALSE(HasObject("Moon"));
    session.Stop();
    m_dialog.Update(m_context, LevelConflictResponse::Ask);
    EXPECT_TRUE(HasObject("Moon"));
    m_levels.SetPlaySession(nullptr);

    std::filesystem::path file = CollectionFile();
    Editor::LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
    ASSERT_TRUE(editing.OpenLevelObjectEditor(variant));
    RenameOutside(file, "Moon", "Sun");
    RefreshAndUpdate();
    EXPECT_TRUE(editing.IsEditingLevelObject());
    ASSERT_TRUE(editing.CloseLevelObjectEditor(Editor::EditorChanges::Discard));
    m_dialog.Update(m_context, LevelConflictResponse::Ask);
    EXPECT_TRUE(HasObject("Sun"));
}

TEST_F(LevelConflictTests, AnAutomatedRunReportsTheConflict)
{
    std::filesystem::path file = CollectionFile();
    CreateUnsavedObject("Mine");
    RenameOutside(file, "Ground", "Meadow");
    std::string changed = *Core::FileSystem::ReadText(file);
    Core::Log::Clear();
    RefreshAndUpdate(LevelConflictResponse::Report);
    EXPECT_FALSE(m_dialog.IsAsking());
    EXPECT_TRUE(HasObject("Mine"));
    EXPECT_EQ(Core::FileSystem::ReadText(file), changed);
    std::string expected = Editor::Text(Editor::EditorText::LevelChangedOnDisk, m_levels.GetEditLevel()->GetName());
    int reports = 0;
    Core::Log::ForEach([&](const Core::LogEntry& entry) { reports += entry.level == Core::LogLevel::Error && entry.message == expected; });
    EXPECT_EQ(reports, 1);
}

TEST_F(LevelConflictTests, ADeletedCollectionComesBackWithItsFile)
{
    std::filesystem::path file = CollectionFile();
    std::filesystem::path meta = Assets::AssetDatabase::Get().MetaPathFor(file);
    std::filesystem::rename(file, m_root / "Away");
    std::filesystem::rename(meta, m_root / "Away.meta");
    RefreshAndUpdate();
    EXPECT_FALSE(HasObject("Ground"));
    std::filesystem::rename(m_root / "Away", file);
    std::filesystem::rename(m_root / "Away.meta", meta);
    RefreshAndUpdate();
    EXPECT_TRUE(HasObject("Ground"));
}

TEST_F(LevelConflictTests, AnUnreadableLevelFileLeavesTheLevelOpen)
{
    std::filesystem::path file = LevelFile();
    std::string original = *Core::FileSystem::ReadText(file);
    ASSERT_TRUE(Core::FileSystem::WriteText(file, original.substr(0, original.size() / 2)));
    RefreshAndUpdate();
    EXPECT_TRUE(HasObject("Ground"));
    EXPECT_FALSE(m_levels.SaveLevel());
    ASSERT_TRUE(Core::FileSystem::WriteText(file, original));
    RefreshAndUpdate();
    EXPECT_TRUE(HasObject("Ground"));
    EXPECT_TRUE(m_levels.SaveLevel());
}

TEST_F(LevelConflictTests, RecoveredChangesDoNotOverwriteNewerFiles)
{
    std::filesystem::path file = CollectionFile();
    CreateUnsavedObject("Mine");
    m_context.GetRecoveryService().KeepForNextSession();
    m_context.GetProjectService().CloseProject();
    RenameOutside(file, "Ground", "Meadow");
    std::string changed = *Core::FileSystem::ReadText(file);
    ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
    ASSERT_TRUE(Tests::Succeeded(m_context.GetRecoveryService().Restore()));
    EXPECT_TRUE(HasObject("Mine"));
    EXPECT_FALSE(m_levels.SaveLevel());
    EXPECT_EQ(Core::FileSystem::ReadText(file), changed);
}

TEST_F(LevelConflictTests, ALevelNestedTooDeeplyToBeSavedIsRecovered)
{
    Level::Level& level = *m_levels.GetEditLevel();
    CreateUnsavedObject("Mine");
    LevelObject* deepest = level.FindObjectByName("Mine");
    for (int i = 0; i < Serialization::MaximumJsonDepth; ++i)
    {
        deepest = *level.CreateObject(LevelObject::StaticType(), nullptr, deepest);
    }
    deepest->SetName("Deepest");
    EXPECT_FALSE(m_levels.SaveLevel());
    m_context.GetRecoveryService().KeepForNextSession();
    m_context.GetProjectService().CloseProject();
    ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
    ASSERT_TRUE(Tests::Succeeded(m_context.GetRecoveryService().Restore()));
    EXPECT_TRUE(HasObject("Deepest"));
}
