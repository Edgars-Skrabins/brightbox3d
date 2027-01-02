#include "Common/TestUtilities.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Framework/SaveStore.h"
#include "Framework/SaveTestTypes.h"
#include "Level/Level.h"
#include "Reflection/TypeRedirects.h"

#include <gtest/gtest.h>

using namespace DeimosForge;
using namespace DeimosForge::Tests;
using Core::EngineText;
using Framework::GameData;
using Framework::SaveStore;

namespace
{
    Reflection::TypeRedirectRegistration<HeroProgress> s_renamedProgress("FormerHeroProgress");

    class SaveTests : public ::testing::Test
    {
    protected:
        HeroProgress& Progress(Level::Level& level)
        {
            return *static_cast<HeroProgress*>(GameData::GetOrCreate(level, HeroProgress::StaticType()));
        }

        void WriteSave(const std::string& slot, const std::string& text)
        {
            ASSERT_TRUE(Core::FileSystem::WriteText(m_directory / (slot + ".save"), text));
        }

        std::filesystem::path m_directory = MakeTempDirectory("Saves");
        SaveStore m_store{ m_directory };
        Level::Level m_level;
    };
}

TEST_F(SaveTests, ThereIsOneObjectPerType)
{
    HeroProgress& progress = Progress(m_level);
    EXPECT_EQ(&Progress(m_level), &progress);
    GameData* options = GameData::GetOrCreate(m_level, GameOptions::StaticType());
    ASSERT_NE(options, nullptr);
    EXPECT_EQ(m_level.GetEngineObjects().size(), 2u);
}

TEST_F(SaveTests, LoadingBringsBackWhatWasSaved)
{
    HeroProgress& progress = Progress(m_level);
    progress.m_coins = 12;
    progress.m_visited = { "Cave", "Tower" };
    ASSERT_TRUE(Succeeded(m_store.Save("slot1", m_level)));
    progress.m_coins = 99;
    progress.m_visited.clear();
    ASSERT_TRUE(Succeeded(m_store.Load("slot1", m_level)));
    EXPECT_EQ(progress.m_coins, 12);
    EXPECT_EQ(progress.m_visited, (std::vector<std::string>{ "Cave", "Tower" }));

    Level::Level later;
    ASSERT_TRUE(Succeeded(m_store.Load("slot1", later)));
    EXPECT_EQ(Progress(later).m_coins, 12);
}

TEST_F(SaveTests, WrongSlotNamesAreRefused)
{
    for (const std::string& slot : { std::string("../slot"), std::string(), std::string(65, 'a'), std::string("a.b") })
    {
        for (const Core::Result<void>& result : { m_store.Save(slot, m_level), m_store.Load(slot, m_level), m_store.Delete(slot) })
        {
            ASSERT_FALSE(result) << slot;
            EXPECT_EQ(result.GetError().GetId(), EngineText::SaveSlotInvalid);
        }
    }
    EXPECT_TRUE(std::filesystem::is_empty(m_directory));
    EXPECT_TRUE(Succeeded(m_store.Save(std::string(61, 'a') + " -_", m_level)));
}

TEST_F(SaveTests, ADamagedOrMissingSaveLeavesTheDataAsItWas)
{
    Progress(m_level).m_coins = 7;
    WriteSave("cut", R"({ "version": 1, "savedAt": 5, "data": [{ "$type": "HeroProgress", "prop)");
    WriteSave("newer", R"({ "version": 2, "savedAt": 5, "data": [] })");
    WriteSave("entry", R"({ "version": 1, "savedAt": 5, "data": [{ "$type": "HeroProgress", "properties": { "m_coins": 1 } }, 3] })");
    for (const char* slot : { "cut", "newer", "entry", "missing" })
    {
        EXPECT_FALSE(m_store.Load(slot, m_level)) << slot;
        EXPECT_EQ(Progress(m_level).m_coins, 7) << slot;
    }
}

TEST_F(SaveTests, WhatASaveDoesNotKnowGetsItsDefault)
{
    Progress(m_level).m_coins = 7;
    Progress(m_level).m_lives = 1;
    auto* options = static_cast<GameOptions*>(GameData::GetOrCreate(m_level, GameOptions::StaticType()));
    options->m_volume = 0.1f;
    WriteSave("old", R"({ "version": 1, "savedAt": 5, "data": [{ "$type": "RemovedClass", "properties": {} }, { "$type": "HeroProgress", "properties": { "m_coins": 3 } }] })");
    ASSERT_TRUE(Succeeded(m_store.Load("old", m_level)));
    EXPECT_EQ(Progress(m_level).m_coins, 3);
    EXPECT_EQ(Progress(m_level).m_lives, 3);
    EXPECT_FLOAT_EQ(options->m_volume, 1.0f);
}

TEST_F(SaveTests, ARenamedClassStillLoads)
{
    WriteSave("renamed", R"({ "version": 1, "savedAt": 5, "data": [{ "$type": "FormerHeroProgress", "properties": { "m_coins": 4 } }] })");
    ASSERT_TRUE(Succeeded(m_store.Load("renamed", m_level)));
    EXPECT_EQ(Progress(m_level).m_coins, 4);
}

TEST_F(SaveTests, TheListIsSortedByTimeAndFollowsDeletes)
{
    WriteSave("old", R"({ "version": 1, "savedAt": 100, "data": [] })");
    WriteSave("new", R"({ "version": 1, "savedAt": 300, "data": [] })");
    WriteSave("middle", R"({ "version": 1, "savedAt": 200, "data": [] })");
    WriteSave("damaged", "{");
    auto slots = [&]
    {
        std::vector<std::string> names;
        for (const Framework::SaveInfo& save : m_store.GetSaves())
        {
            names.push_back(save.slot);
        }
        return names;
    };
    EXPECT_EQ(slots(), (std::vector<std::string>{ "new", "middle", "old" }));
    ASSERT_TRUE(Succeeded(m_store.Delete("middle")));
    EXPECT_EQ(slots(), (std::vector<std::string>{ "new", "old" }));
    EXPECT_FALSE(m_store.Delete("middle"));
}
