#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "Level/Level.h"
#include "Level/LevelSerializer.h"
#include "Level/LevelStreaming.h"
#include "Level/LevelTestTypes.h"
#include "Reflection/GameErrors.h"
#include "Reflection/TypeRegistry.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <stdexcept>
#include <thread>

using namespace DeimosForge;
using DeimosForge::Level::LevelObject;

TEST(StreamingTests, LoadsAndUnloadsCollectionsDuringPlay)
{
    std::filesystem::path root = Tests::MakeTempDirectory("Streaming");
    std::filesystem::create_directories(root / "Assets");
    Assets::AssetDatabase::Get().Open(root);

    Level::Level authoring;
    Level::LevelCollection* source = authoring.AddCollection("Dungeon");
    for (int i = 0; i < 25; ++i)
    {
        LevelObject* object = *authoring.CreateObject(Tests::TestPlayer::StaticType(), source);
        object->GetTransform().SetLocalPosition({ static_cast<float>(i), 0.0f, 0.0f });
    }
    Serialization::JsonDocument document;
    Level::LevelSerializer::WriteCollection(*source, document, document.GetAllocator());
    Core::Guid dungeon = Assets::AssetDatabase::Get().CreateJsonAsset("Dungeon.collection", document);
    ASSERT_TRUE(dungeon.IsValid());

    Tests::LifecycleLog().clear();
    Level::Level level;
    level.BeginPlay();
    Level::LevelCollection* loaded = nullptr;
    int callbacks = 0;
    Level::LevelStreaming::LoadAsync(level, dungeon, [&](Level::LevelCollection* collection)
    {
        loaded = collection;
        ++callbacks;
    });
    EXPECT_TRUE(Level::LevelStreaming::Get(&level)->IsLoading(dungeon));
    auto start = std::chrono::steady_clock::now();
    while (!loaded && std::chrono::steady_clock::now() - start < std::chrono::seconds(10))
    {
        level.Update(1.0f / 60.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    ASSERT_NE(loaded, nullptr);
    EXPECT_EQ(callbacks, 1);
    EXPECT_EQ(loaded->GetRoots().size(), 25u);
    EXPECT_EQ(loaded->GetName(), "Dungeon");
    EXPECT_TRUE(std::count(Tests::LifecycleLog().begin(), Tests::LifecycleLog().end(), "Player:Load") == 25);
    level.Update(1.0f / 60.0f);
    EXPECT_TRUE(std::count(Tests::LifecycleLog().begin(), Tests::LifecycleLog().end(), "Player:Start") == 25);

    EXPECT_TRUE(Level::LevelStreaming::Unload(level, dungeon));
    level.Update(1.0f / 60.0f);
    level.Update(1.0f / 60.0f);
    EXPECT_EQ(level.FindCollection(dungeon), nullptr);
    EXPECT_EQ(level.FindObjectsOfType<Tests::TestPlayer>().size(), 0u);
    EXPECT_TRUE(std::count(Tests::LifecycleLog().begin(), Tests::LifecycleLog().end(), "Player:Destroy") == 25);
    level.EndPlay();

    Assets::AssetDatabase::Get().Close();
    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST(StreamingTests, ReloadingAnUnloadedCollectionInTheSameFrameKeepsIt)
{
    std::filesystem::path root = Tests::MakeTempDirectory("StreamingReload");
    Assets::AssetDatabase::Get().Open(root);
    Level::Level authoring;
    Level::LevelCollection* source = authoring.AddCollection("Cave");
    ASSERT_TRUE(Tests::Succeeded(authoring.CreateObject(LevelObject::StaticType(), source)));
    Serialization::JsonDocument document;
    Level::LevelSerializer::WriteCollection(*source, document, document.GetAllocator());
    Core::Guid cave = Assets::AssetDatabase::Get().CreateJsonAsset("Cave.collection", document);

    Level::Level level;
    level.BeginPlay();
    Level::LevelStreaming* streaming = Level::LevelStreaming::Get(&level);
    streaming->LoadCollectionAsync(cave);
    streaming->FlushPending();
    ASSERT_TRUE(streaming->IsLoaded(cave));

    int callbacks = 0;
    EXPECT_TRUE(streaming->UnloadCollection(cave));
    EXPECT_FALSE(streaming->IsLoaded(cave));
    EXPECT_FALSE(streaming->UnloadCollection(cave));
    streaming->LoadCollectionAsync(cave, [&](Level::LevelCollection*) { ++callbacks; });
    auto start = std::chrono::steady_clock::now();
    while (callbacks == 0 && std::chrono::steady_clock::now() - start < std::chrono::seconds(10))
    {
        level.Update(1.0f / 60.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    level.Update(1.0f / 60.0f);
    level.Update(1.0f / 60.0f);
    EXPECT_EQ(callbacks, 1);
    ASSERT_TRUE(streaming->IsLoaded(cave));
    EXPECT_EQ(level.FindCollection(cave)->GetRoots().size(), 1u);

    EXPECT_TRUE(streaming->UnloadCollection(cave));
    streaming->LoadCollectionAsync(cave);
    streaming->FlushPending();
    level.Update(1.0f / 60.0f);
    ASSERT_TRUE(streaming->IsLoaded(cave));
    EXPECT_EQ(level.FindCollection(cave)->GetRoots().size(), 1u);
    level.EndPlay();
    Assets::AssetDatabase::Get().Close();
    std::filesystem::remove_all(root);
}

TEST(StreamingTests, AThrowingCallbackDoesNotStopLaterLoads)
{
    std::filesystem::path root = Tests::MakeTempDirectory("StreamingThrow");
    Assets::AssetDatabase::Get().Open(root);
    Level::Level authoring;
    Serialization::JsonDocument document;
    Level::LevelSerializer::WriteCollection(*authoring.AddCollection("Hall"), document, document.GetAllocator());
    Core::Guid first = Assets::AssetDatabase::Get().CreateJsonAsset("First.collection", document);
    Core::Guid second = Assets::AssetDatabase::Get().CreateJsonAsset("Second.collection", document);

    Level::Level level;
    level.BeginPlay();
    Reflection::GameErrors::Take();
    Reflection::GameErrors::ForgetReported();
    Level::LevelStreaming* streaming = Level::LevelStreaming::Get(&level);
    int callbacks = 0;
    streaming->LoadCollectionAsync(first, [](Level::LevelCollection*) { throw std::runtime_error("callback failed"); });
    streaming->LoadCollectionAsync(first, [&](Level::LevelCollection*) { ++callbacks; });
    auto updateUntilLoaded = [&](const Core::Guid& collection)
    {
        auto start = std::chrono::steady_clock::now();
        while (!streaming->IsLoaded(collection) && std::chrono::steady_clock::now() - start < std::chrono::seconds(3))
        {
            level.Update(1.0f / 60.0f);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return streaming->IsLoaded(collection);
    };
    EXPECT_TRUE(updateUntilLoaded(first));
    EXPECT_EQ(callbacks, 1);
    std::vector<Reflection::GameError> errors = Reflection::GameErrors::Take();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0].callback, Reflection::GameCallback::StreamingFinished);
    EXPECT_EQ(errors[0].message, "callback failed");

    streaming->LoadCollectionAsync(second);
    EXPECT_TRUE(updateUntilLoaded(second));
    level.EndPlay();
    Assets::AssetDatabase::Get().Close();
    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST(StreamingTests, UnloadingCancelsAPendingLoad)
{
    std::filesystem::path root = Tests::MakeTempDirectory("StreamingCancel");
    Assets::AssetDatabase::Get().Open(root);
    Level::Level authoring;
    Serialization::JsonDocument document;
    Level::LevelSerializer::WriteCollection(*authoring.AddCollection("Vault"), document, document.GetAllocator());
    Core::Guid vault = Assets::AssetDatabase::Get().CreateJsonAsset("Vault.collection", document);

    Level::Level level;
    level.BeginPlay();
    Level::LevelStreaming* streaming = Level::LevelStreaming::Get(&level);
    int cancelled = 0;
    auto countCancelled = [&](Level::LevelCollection* collection) { cancelled += collection ? 0 : 1; };
    streaming->LoadCollectionAsync(vault, countCancelled);
    EXPECT_TRUE(streaming->UnloadCollection(vault));
    EXPECT_EQ(cancelled, 1);
    EXPECT_FALSE(streaming->IsLoading(vault));
    EXPECT_FALSE(streaming->UnloadCollection(vault));
    streaming->FlushPending();
    EXPECT_FALSE(streaming->IsLoaded(vault));

    streaming->LoadCollectionAsync(vault);
    streaming->FlushPending();
    ASSERT_TRUE(streaming->IsLoaded(vault));
    EXPECT_TRUE(streaming->UnloadCollection(vault));
    streaming->LoadCollectionAsync(vault, countCancelled);
    EXPECT_TRUE(streaming->UnloadCollection(vault));
    EXPECT_EQ(cancelled, 2);
    level.Update(1.0f / 60.0f);
    streaming->FlushPending();
    EXPECT_FALSE(streaming->IsLoaded(vault));

    int loaded = 0;
    streaming->LoadCollectionAsync(vault, countCancelled);
    streaming->UnloadCollection(vault);
    streaming->LoadCollectionAsync(vault, [&](Level::LevelCollection* collection) { loaded += collection ? 1 : 0; });
    streaming->FlushPending();
    EXPECT_TRUE(streaming->IsLoaded(vault));
    EXPECT_EQ(loaded, 1);
    EXPECT_EQ(cancelled, 3);
    level.EndPlay();
    Assets::AssetDatabase::Get().Close();
    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST(StreamingTests, UnloadingAModuleDropsCallbacksButKeepsLoading)
{
    std::filesystem::path root = Tests::MakeTempDirectory("StreamingModule");
    Assets::AssetDatabase::Get().Open(root);
    Level::Level authoring;
    Serialization::JsonDocument document;
    Level::LevelSerializer::WriteCollection(*authoring.AddCollection("Vault"), document, document.GetAllocator());
    Core::Guid vault = Assets::AssetDatabase::Get().CreateJsonAsset("Vault.collection", document);

    Level::Level level;
    level.BeginPlay();
    int calls = 0;
    Level::LevelStreaming::LoadAsync(level, vault, [&](Level::LevelCollection*) { ++calls; });
    Reflection::TypeRegistry::OnModuleUnloading().Broadcast("Game");
    Level::LevelStreaming::Get(&level)->FlushPending();
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE(Level::LevelStreaming::Get(&level)->IsLoaded(vault));
    level.EndPlay();
    Assets::AssetDatabase::Get().Close();
}

TEST(StreamingTests, ObjectsThatKeepRespawningDoNotOutliveTheirUnloadedCollection)
{
    Core::Guid asset = Core::Guid::Generate();
    Level::Level level;
    level.AddCollection("Main");
    Level::LevelCollection* collection = level.AddCollection("Unloaded", asset);
    Level::LevelObject* object = *level.CreateObject(Level::LevelObject::StaticType(), collection);
    Core::Result<Tests::CreatesRootOnDestroy*> respawning = object->AddComponent<Tests::CreatesRootOnDestroy>();
    ASSERT_TRUE(Tests::Succeeded(respawning));
    (*respawning)->m_isRepeating = true;
    level.BeginPlay();
    ASSERT_TRUE(Level::LevelStreaming::Unload(level, asset));
    level.Update(1.0f / 60.0f);
    level.Update(1.0f / 60.0f);
    EXPECT_EQ(level.FindCollection(asset), nullptr);
    EXPECT_EQ(level.GetObjectCount(), 0u);
}
