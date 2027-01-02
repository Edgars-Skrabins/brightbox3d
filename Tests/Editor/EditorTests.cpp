#include "Assets/AssetDatabase.h"
#include "Common/TestUtilities.h"
#include "CompileCache.h"
#include "Core/EngineInfo.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Editor/ProjectFixture.h"
#include "EditorContext.h"
#include "Framework/LevelGameplaySettings.h"
#include "GameBuilder.h"
#include "Geometry/ModelAsset.h"
#include "HotReload.h"
#include "Level/LevelSerializer.h"
#include "Level/LevelTestTypes.h"
#include "Panels/Assets/AssetActions.h"
#include "Panels/LevelView/GizmoEdit.h"
#include "PlaySession.h"
#include "Reflection/TypeRegistry.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/Light.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/EngineStamp.h"
#include "Runtime/GameSources.h"
#include "Runtime/ProjectUpgrade.h"
#include "Scripts/PendingScriptComponent.h"
#include "Scripts/ScriptFiles.h"
#include "Serialization/ObjectSerializer.h"
#include "UnsavedChangesDialog.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace DeimosForge;
using DeimosForge::Editor::EditorContext;
using DeimosForge::Level::LevelObject;
using DeimosForge::Level::LevelSerializer;
using DeimosForge::Tests::ProjectFixture;

namespace
{
    void WriteFile(const std::filesystem::path& path, const std::string& text)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        stream << text;
    }
}

TEST_F(ProjectFixture, NewProjectHasStartupLevelWithDefaults)
{
    ASSERT_NE(m_context.GetLevelService().GetEditLevel(), nullptr);
    EXPECT_TRUE(m_context.GetProjectService().GetProject().GetStartupLevel().IsValid());
    EXPECT_NE(m_context.GetLevelService().GetEditLevel()->FindObjectByName("Directional Light"), nullptr);
    EXPECT_NE(m_context.GetLevelService().GetEditLevel()->FindObjectByName("Ground"), nullptr);
    EXPECT_FALSE(m_context.GetLevelService().IsDirty());
}

TEST_F(ProjectFixture, CreateDeleteUndoRedo)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    size_t initial = level->GetObjectCount();
    LevelObject* cube = m_context.GetObjectEditService().CreateModelObject(Rendering::BuiltinAssets::Cube(), "Cube", { 1, 2, 3 });
    ASSERT_NE(cube, nullptr);
    Core::Guid id = cube->GetId();
    EXPECT_TRUE(m_context.GetLevelService().IsDirty());
    EXPECT_EQ(level->GetObjectCount(), initial + 1);

    m_context.GetUndoService().Undo();
    EXPECT_EQ(level->FindObject(id), nullptr);
    m_context.GetUndoService().Redo();
    ASSERT_NE(level->FindObject(id), nullptr);
    EXPECT_NEAR(level->FindObject(id)->GetTransform().GetPosition().y, 2.0f, 1.0e-4f);

    m_context.GetSelectionService().Select(id);
    m_context.GetObjectEditService().DeleteSelection();
    EXPECT_EQ(level->FindObject(id), nullptr);
    m_context.GetUndoService().Undo();
    EXPECT_NE(level->FindObject(id), nullptr);
}

TEST_F(ProjectFixture, PropertyChangesAreUndoable)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Thing");
    Core::Guid id = object->GetId();
    Serialization::JsonDocument before;
    Editor::ObjectEditService::Snapshot(*object, before);
    object->GetTransform().SetLocalPosition({ 5, 0, 0 });
    object->SetName("Renamed");
    m_context.GetUndoService().RecordObjectChange(id, before, "Edit");
    m_context.GetUndoService().Undo();
    ASSERT_NE(level->FindObject(id), nullptr);
    EXPECT_EQ(level->FindObject(id)->GetName(), "Thing");
    EXPECT_NEAR(level->FindObject(id)->GetTransform().GetPosition().x, 0.0f, 1.0e-4f);
    m_context.GetUndoService().Redo();
    EXPECT_EQ(level->FindObject(id)->GetName(), "Renamed");
}

TEST_F(ProjectFixture, ReparentAndDuplicate)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* parent = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Parent");
    LevelObject* child = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Child");
    Core::Guid childId = child->GetId();
    m_context.GetObjectEditService().Reparent(*child, parent, nullptr, std::nullopt);
    EXPECT_EQ(level->FindObject(childId)->GetParent(), parent);
    m_context.GetUndoService().Undo();
    EXPECT_EQ(level->FindObject(childId)->GetParent(), nullptr);
    m_context.GetUndoService().Redo();
    EXPECT_EQ(level->FindObject(childId)->GetParent(), parent);

    m_context.GetSelectionService().Select(parent->GetId());
    size_t count = level->GetObjectCount();
    m_context.GetObjectEditService().DuplicateSelection();
    EXPECT_EQ(level->GetObjectCount(), count + 2);
    LevelObject* copy = m_context.GetSelectionService().GetPrimarySelection();
    ASSERT_NE(copy, nullptr);
    EXPECT_NE(copy->GetId(), parent->GetId());
    EXPECT_EQ(copy->GetChildren().size(), 1u);
}

TEST_F(ProjectFixture, DuplicatingAParentAndItsChildCopiesTheChildOnce)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    LevelObject* parent = objects.CreateObject(LevelObject::StaticType(), "Parent");
    LevelObject* child = objects.CreateObject(LevelObject::StaticType(), "Child", parent);
    m_context.GetSelectionService().SetSelection({ child->GetId(), parent->GetId() });
    size_t count = level->GetObjectCount();
    objects.DuplicateSelection();
    EXPECT_EQ(level->GetObjectCount(), count + 2);
    EXPECT_EQ(parent->GetChildren().size(), 1u);
}

TEST_F(ProjectFixture, AVariantCanBeMadeFromAPlacedInstance)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* crate = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Crate");
    m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Lid", crate);
    Core::Guid id = crate->GetId();
    Core::Guid first = m_context.GetAssetCreationService().CreateVariantAsset(*crate, "");
    Core::Guid second = m_context.GetAssetCreationService().CreateVariantAsset(*level->FindObject(id), "");
    LevelObject* placed = level->FindObject(id);
    ASSERT_NE(placed, nullptr);
    EXPECT_NE(first, second);
    EXPECT_EQ(placed->GetLink().asset, second);
    EXPECT_EQ(placed->GetChildren().size(), 1u);
}

TEST_F(ProjectFixture, AChildOfAPlacedVariantCannotBecomeAVariant)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Core::Guid levelAsset = levels.GetEditLevel()->GetAsset();
    LevelObject* crate = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Crate");
    m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Lid", crate);
    Core::Guid id = crate->GetId();
    ASSERT_TRUE(m_context.GetAssetCreationService().CreateVariantAsset(*crate, "").IsValid());
    LevelObject* lid = levels.GetEditLevel()->FindObject(id)->GetChildren()[0];

    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*lid, "");
    ASSERT_TRUE(levels.SaveLevel());
    ASSERT_TRUE(levels.OpenLevel(levelAsset));
    EXPECT_EQ(levels.GetEditLevel()->FindObject(id)->GetChildren().size(), 1u);
    EXPECT_FALSE(variant.IsValid());
    EXPECT_EQ(Assets::AssetDatabase::Get().GetRecords(Assets::AssetType::LevelObjectVariant).size(), 1u);
}

TEST_F(ProjectFixture, AssetsMadeFromObjectsGetValidFileNames)
{
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    auto createFrom = [&](const std::string& name)
    {
        LevelObject* object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), name);
        const Assets::AssetRecord* record = database.FindRecord(m_context.GetAssetCreationService().CreateVariantAsset(*object, ""));
        return record ? record->path : std::string();
    };
    EXPECT_EQ(createFrom("Door/Left"), "Door_Left.variant");
    EXPECT_EQ(createFrom("What?"), "What_.variant");
    EXPECT_EQ(createFrom("../Outside"), "_._Outside.variant");
    EXPECT_EQ(createFrom(".hidden"), "_hidden.variant");
    LevelObject* object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "A:B");
    const Assets::AssetRecord* record = database.FindRecord(m_context.GetAssetCreationService().CreateTemplateAsset(object, ""));
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->path, "A_B.template");
}

TEST_F(ProjectFixture, SaveAndReloadLevel)
{
    LevelObject* cube = m_context.GetObjectEditService().CreateModelObject(Rendering::BuiltinAssets::Cube(), "SavedCube", { 0, 1, 0 });
    Core::Guid id = cube->GetId();
    ASSERT_TRUE(m_context.GetLevelService().SaveLevel());
    EXPECT_FALSE(m_context.GetLevelService().IsDirty());
    Core::Guid levelAsset = m_context.GetLevelService().GetEditLevel()->GetAsset();
    ASSERT_TRUE(m_context.GetLevelService().OpenLevel(levelAsset));
    ASSERT_NE(m_context.GetLevelService().GetEditLevel()->FindObject(id), nullptr);
    EXPECT_EQ(m_context.GetLevelService().GetEditLevel()->FindObject(id)->GetName(), "SavedCube");
}

TEST_F(ProjectFixture, LevelObjectAssetsLinkAndEditInIsolation)
{
    LevelObject* cube = m_context.GetObjectEditService().CreateModelObject(Rendering::BuiltinAssets::Cube(), "Crate", { 0, 0, 0 });
    Core::Guid id = cube->GetId();
    Core::Guid asset = m_context.GetAssetCreationService().CreateVariantAsset(*cube, "");
    ASSERT_TRUE(asset.IsValid());
    LevelObject* linked = m_context.GetLevelService().GetEditLevel()->FindObject(id);
    ASSERT_NE(linked, nullptr);
    EXPECT_TRUE(linked->GetLink().isRoot);
    LevelObject* second = m_context.GetObjectEditService().InstantiateLevelObject(asset, { 3, 0, 0 });
    ASSERT_NE(second, nullptr);
    Core::Guid secondId = second->GetId();

    ASSERT_TRUE(m_context.GetLevelObjectEditService().OpenLevelObjectEditor(asset));
    EXPECT_TRUE(m_context.GetLevelObjectEditService().IsEditingLevelObject());
    LevelObject* root = m_context.GetLevelService().GetEditLevel()->GetCollections().front()->GetRoots().front();
    root->SetName("CrateRenamed");
    LevelObject* child = *m_context.GetLevelService().GetEditLevel()->CreateObject(LevelObject::StaticType(), nullptr, root);
    child->SetName("Lid");
    m_context.GetLevelService().MarkDirty(*root);
    m_context.GetLevelObjectEditService().CloseLevelObjectEditor(Editor::EditorChanges::Save);
    EXPECT_FALSE(m_context.GetLevelObjectEditService().IsEditingLevelObject());

    LevelObject* refreshed = m_context.GetLevelService().GetEditLevel()->FindObject(secondId);
    ASSERT_NE(refreshed, nullptr);
    ASSERT_EQ(refreshed->GetChildren().size(), 1u);
    EXPECT_EQ(refreshed->GetChildren()[0]->GetName(), "Lid");
}

TEST_F(ProjectFixture, PlaySessionRevertsUnlessKept)
{
    LevelObject* a = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "A");
    LevelObject* b = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "B");
    Core::Guid idA = a->GetId();
    Core::Guid idB = b->GetId();
    Editor::PlaySession session(m_context);
    m_context.GetLevelService().SetPlaySession(&session);
    ASSERT_TRUE(session.Start());
    EXPECT_TRUE(m_context.GetLevelService().IsPlaying());
    session.GetLevel()->FindObject(idA)->GetTransform().SetLocalPosition({ 9, 9, 9 });
    session.GetLevel()->FindObject(idB)->GetTransform().SetLocalPosition({ 7, 7, 7 });
    session.ToggleKeepChanges(idB);
    session.Tick(0.016f);
    session.Stop();
    m_context.GetLevelService().SetPlaySession(nullptr);
    EXPECT_NEAR(m_context.GetLevelService().GetEditLevel()->FindObject(idA)->GetTransform().GetPosition().x, 0.0f, 1.0e-4f);
    EXPECT_NEAR(m_context.GetLevelService().GetEditLevel()->FindObject(idB)->GetTransform().GetPosition().x, 7.0f, 1.0e-4f);
}

TEST_F(ProjectFixture, KeptPlayModeChangesAreSavedWithTheLevel)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Core::Guid id = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Kept")->GetId();
    ASSERT_TRUE(levels.SaveLevel());
    Core::Guid asset = levels.GetEditLevel()->GetAsset();
    Level::LevelCollection* collection = levels.GetEditLevel()->FindObject(id)->GetCollection();
    Editor::PlaySession session(m_context);
    levels.SetPlaySession(&session);
    ASSERT_TRUE(session.Start());
    session.GetLevel()->FindObject(id)->GetTransform().SetLocalPosition({ 7, 7, 7 });
    session.ToggleKeepChanges(id);
    session.Stop();
    levels.SetPlaySession(nullptr);
    EXPECT_EQ(levels.GetEditLevel()->FindObject(id)->GetCollection(), collection);
    EXPECT_TRUE(levels.IsDirty());
    ASSERT_TRUE(levels.SaveLevel());
    ASSERT_TRUE(levels.OpenLevel(asset));
    LevelObject* reopened = levels.GetEditLevel()->FindObject(id);
    ASSERT_NE(reopened, nullptr);
    EXPECT_NEAR(reopened->GetTransform().GetLocalPosition().x, 7.0f, 1.0e-4f);
}

TEST_F(ProjectFixture, KeptPlayModeChangesCanBeUndone)
{
    LevelObject* parent = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Parent");
    Core::Guid rootId = parent->GetId();
    Core::Guid childId = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Child", parent)->GetId();
    for (const Core::Guid& id : { rootId, childId })
    {
        Editor::PlaySession session(m_context);
        m_context.GetLevelService().SetPlaySession(&session);
        ASSERT_TRUE(session.Start());
        session.GetLevel()->FindObject(id)->GetTransform().SetLocalPosition({ 7, 7, 7 });
        session.ToggleKeepChanges(id);
        session.Stop();
        m_context.GetLevelService().SetPlaySession(nullptr);
        EXPECT_NEAR(m_context.GetLevelService().GetEditLevel()->FindObject(id)->GetTransform().GetLocalPosition().x, 7.0f, 1.0e-4f);
        m_context.GetUndoService().Undo();
        LevelObject* undone = m_context.GetLevelService().GetEditLevel()->FindObject(id);
        ASSERT_NE(undone, nullptr);
        EXPECT_NEAR(undone->GetTransform().GetLocalPosition().x, 0.0f, 1.0e-4f);
        m_context.GetUndoService().Redo();
        EXPECT_NEAR(m_context.GetLevelService().GetEditLevel()->FindObject(id)->GetTransform().GetLocalPosition().x, 7.0f, 1.0e-4f);
    }
}

TEST_F(ProjectFixture, EveryScriptTemplateCompilesAndRegisters)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    for (size_t index = 0; index < static_cast<size_t>(Editor::ScriptTemplate::Count); ++index)
    {
        Editor::ScriptTemplate scriptTemplate = static_cast<Editor::ScriptTemplate>(index);
        std::string className = std::string("Template") + Editor::GetScriptTemplateInfo(scriptTemplate).fileStem;
        ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::ValidateNewClassName(className, m_context.GetScriptLibrary())));
        ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::CreateScript(scripts, "Templates", className, scriptTemplate)));
    }
    EXPECT_FALSE(Editor::ScriptFiles::ValidateNewClassName("2Fast", m_context.GetScriptLibrary()));
    EXPECT_FALSE(Editor::ScriptFiles::ValidateNewClassName("LevelObject", m_context.GetScriptLibrary()));
    m_context.GetScriptLibrary().Refresh();
    EXPECT_FALSE(Editor::ScriptFiles::ValidateNewClassName("TemplateComponent", m_context.GetScriptLibrary()));

    Editor::HotReload reload(m_context);
    reload.RequestCompile();
    auto start = std::chrono::steady_clock::now();
    do
    {
        reload.Update();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
    ASSERT_EQ(reload.GetState(), Editor::CompileState::Succeeded) << reload.GetStatusText();
    EXPECT_TRUE(Runtime::GameSources::IsModuleCurrent(m_context.GetProjectService().GetProject()));
    for (size_t index = 0; index < static_cast<size_t>(Editor::ScriptTemplate::Count); ++index)
    {
        const Editor::ScriptTemplateInfo& info = Editor::GetScriptTemplateInfo(static_cast<Editor::ScriptTemplate>(index));
        const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(std::string("Template") + info.fileStem);
        ASSERT_NE(type, nullptr) << info.fileStem;
        EXPECT_EQ(type->GetBase(), &info.baseType()) << info.fileStem;
        EXPECT_EQ(type->GetHeaderPath(), std::string("Templates/Template") + info.fileStem + ".h");
    }
}

TEST_F(ProjectFixture, ProjectsKeepScriptsApartFromAssets)
{
    Runtime::Project& project = m_context.GetProjectService().GetProject();
    EXPECT_EQ(project.GetScriptsDirectory(), project.GetRoot() / "Scripts");
    EXPECT_TRUE(std::filesystem::is_directory(project.GetScriptsDirectory()));
    EXPECT_TRUE(std::filesystem::is_directory(project.GetAssetsDirectory()));
    EXPECT_FALSE(std::filesystem::exists(project.GetRoot() / "Source"));
    EXPECT_EQ(m_context.GetScriptLibrary().GetRoot(), project.GetScriptsDirectory());
    m_context.GetProjectService().CloseProject();
    EXPECT_TRUE(m_context.GetScriptLibrary().GetRoot().empty());
}

TEST_F(ProjectFixture, PendingScriptComponentWaitsForItsClassAndTarget)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* object = *level->CreateObject(LevelObject::StaticType());
    Core::Guid id = object->GetId();
    const Reflection::TypeInfo& recording = Tests::RecordingComponent::StaticType();

    Editor::PendingScriptComponent pending;
    pending.Request(id, "NotCompiledYet");
    pending.OnReloaded(m_context);
    EXPECT_TRUE(pending.IsPending());
    pending.Clear();
    EXPECT_FALSE(pending.IsPending());

    pending.Request(id, LevelObject::StaticType().GetName());
    pending.OnReloaded(m_context);
    EXPECT_TRUE(pending.IsPending());
    EXPECT_EQ(object->GetComponents().size(), 0u);

    pending.Request(id, recording.GetName());
    pending.OnReloaded(m_context);
    EXPECT_FALSE(pending.IsPending());
    EXPECT_NE(object->GetComponent(recording), nullptr);

    pending.Request(id, recording.GetName());
    level->DestroyObjectImmediate(object);
    pending.OnReloaded(m_context);
    EXPECT_FALSE(pending.IsPending());
}

TEST_F(ProjectFixture, ScriptCreatedFromAddComponentIsAddedAfterCompiling)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* object = *level->CreateObject(LevelObject::StaticType());
    Core::Guid id = object->GetId();
    std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::CreateScript(scripts, "", "Spinner", Editor::ScriptTemplate::Component)));

    Editor::PendingScriptComponent pending;
    pending.Request(id, "Spinner");
    Editor::HotReload reload(m_context);
    reload.OnReloaded = [&] { pending.OnReloaded(m_context); };
    reload.OnCompileFailed = [&] { pending.Clear(); };
    reload.RequestCompile();
    auto start = std::chrono::steady_clock::now();
    do
    {
        reload.Update();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
    ASSERT_EQ(reload.GetState(), Editor::CompileState::Succeeded) << reload.GetStatusText();

    EXPECT_FALSE(pending.IsPending());
    const Reflection::TypeInfo* spinner = Reflection::TypeRegistry::Find("Spinner");
    ASSERT_NE(spinner, nullptr);
    LevelObject* current = m_context.GetLevelService().GetEditLevel()->FindObject(id);
    ASSERT_NE(current, nullptr);
    EXPECT_NE(current->GetComponent(*spinner), nullptr);
    m_context.GetUndoService().Undo();
    current = m_context.GetLevelService().GetEditLevel()->FindObject(id);
    ASSERT_NE(current, nullptr);
    EXPECT_EQ(current->GetComponent(*spinner), nullptr);
}

TEST_F(ProjectFixture, RenamedScriptsKeepSavedObjectsLoading)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::CreateScript(scripts, "", "Wanderer", Editor::ScriptTemplate::LevelObject)));
    Editor::HotReload reload(m_context);
    auto compile = [&]()
    {
        reload.RequestCompile();
        auto start = std::chrono::steady_clock::now();
        do
        {
            reload.Update();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
        return reload.GetState() == Editor::CompileState::Succeeded;
    };
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* wanderer = *level->CreateObject(*Reflection::TypeRegistry::Find("Wanderer"));
    Serialization::JsonDocument saved;
    Editor::ObjectEditService::Snapshot(*wanderer, saved);
    level->DestroyObjectImmediate(wanderer);

    Editor::ScriptLibrary& library = m_context.GetScriptLibrary();
    library.Refresh();
    ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::RenameScript(*library.FindByClass("Wanderer"), "Drifter", library)));
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    const Reflection::TypeInfo* drifter = Reflection::TypeRegistry::Find("Drifter");
    ASSERT_NE(drifter, nullptr);
    EXPECT_EQ(Reflection::TypeRegistry::Find("Wanderer"), drifter);
    LevelObject* restored = Level::LevelSerializer::ReadObject(*level, nullptr, nullptr, saved, Level::Initialization::Immediate);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(&restored->GetType(), drifter);
    level->DestroyObjectImmediate(restored);
}

TEST_F(ProjectFixture, HotReloadCompilesAndPreservesState)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    std::filesystem::path source = m_root / "Scripts";
    WriteFile(source / "Scorer.h", R"(#pragma once

#include "Level/LevelObject.h"

DeimosClass()
class Scorer : public DeimosForge::Level::LevelObject
{
    DeimosBody()
public:
    void OnGameStart() override;
    void OnGameUpdate(float deltaTime) override;

    DeimosProperty(.edit = Edit::Anywhere)
    int m_score = 0;
};
)");
    WriteFile(source / "Scorer.cpp", R"(#include "Scorer.h"

#include "Level/Level.h"

void Scorer::OnGameStart()
{
    GetLevel()->GetTimers().Every(*this, 0.01f, [this] { m_score += 1000; });
}

void Scorer::OnGameUpdate(float deltaTime)
{
    m_score += 1;
}
)");

    Editor::HotReload reload(m_context);
    auto compile = [&]()
    {
        reload.RequestCompile();
        auto start = std::chrono::steady_clock::now();
        do
        {
            reload.Update();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
        return reload.GetState() == Editor::CompileState::Succeeded;
    };
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find("Scorer");
    ASSERT_NE(type, nullptr);
    EXPECT_EQ(type->GetModuleName(), m_context.GetProjectService().GetProject().GetGameModuleName());

    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* parent = *level->CreateObject(LevelObject::StaticType());
    LevelObject* scorer = *level->CreateObject(*type);
    Core::Guid id = scorer->GetId();
    LevelObject* child = *level->CreateObject(LevelObject::StaticType(), nullptr, scorer);
    Core::Guid childId = child->GetId();
    scorer->SetParent(parent);
    scorer->GetTransform().SetLocalPosition({ 4, 5, 6 });
    level->BeginPlay();
    level->Update(0.016f);
    level->Update(0.016f);
    EXPECT_EQ(type->FindProperty("m_score")->GetValue<int>(scorer), 1002);
    type->FindProperty("m_score")->GetValue<int>(scorer) = 41;

    WriteFile(source / "Scorer.h", R"(#pragma once

#include "Level/LevelObject.h"

DeimosClass()
class Scorer : public DeimosForge::Level::LevelObject
{
    DeimosBody()
public:
    void OnGameUpdate(float deltaTime) override;

    DeimosProperty(.edit = Edit::Anywhere)
    int m_score = 0;

    DeimosProperty(.edit = Edit::Anywhere)
    float m_bonus = 2.5f;
};
)");
    WriteFile(source / "Scorer.cpp", R"(#include "Scorer.h"

#include "Core/Debug.h"

void Scorer::OnGameUpdate(float deltaTime)
{
    m_score += 10;
    DeimosForge::Debug::Log("Scorer updated");
}
)");
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    EXPECT_EQ(reload.GetModule().GetGeneration(), 2u);

    const Reflection::TypeInfo* reloaded = Reflection::TypeRegistry::Find("Scorer");
    ASSERT_NE(reloaded, nullptr);
    ASSERT_NE(reloaded->FindProperty("m_bonus"), nullptr);
    LevelObject* restored = level->FindObject(id);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(&restored->GetType(), reloaded);
    EXPECT_EQ(reloaded->FindProperty("m_score")->GetValue<int>(restored), 41);
    EXPECT_FLOAT_EQ(reloaded->FindProperty("m_bonus")->GetValue<float>(restored), 2.5f);
    EXPECT_EQ(restored->GetParent(), parent);
    EXPECT_NEAR(restored->GetTransform().GetLocalPosition().y, 5.0f, 1.0e-4f);
    ASSERT_EQ(restored->GetChildren().size(), 1u);
    EXPECT_EQ(restored->GetChildren()[0]->GetId(), childId);
    EXPECT_EQ(restored->GetChildren()[0]->GetParent(), restored);

    level->Update(0.016f);
    level->Update(0.016f);
    EXPECT_EQ(reloaded->FindProperty("m_score")->GetValue<int>(restored), 61);
    level->EndPlay();
    int gameLogs = 0;
    Core::Log::ForEach([&](const Core::LogEntry& entry)
    {
        if (entry.message == "Scorer updated")
        {
            EXPECT_EQ(entry.source, Core::LogSource::Game);
            EXPECT_NE(entry.file.find("Scorer.cpp"), std::string::npos) << entry.file;
            ++gameLogs;
        }
    });
    EXPECT_EQ(gameLogs, 2);

    reload.OnProjectClosed();
    EXPECT_EQ(Reflection::TypeRegistry::Find("Scorer"), nullptr);
    LevelObject* missing = level->FindObject(id);
    ASSERT_NE(missing, nullptr);
    EXPECT_EQ(missing->GetMissingTypeName(), "Scorer");
}

TEST_F(ProjectFixture, CancellingACompileStopsQuicklyAndKeepsTheModule)
{
    std::filesystem::path source = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    WriteFile(source / "Counter.h", R"(#pragma once

#include "Level/LevelObject.h"

DeimosClass()
class Counter : public DeimosForge::Level::LevelObject
{
    DeimosBody()
public:
    DeimosProperty(.edit = Edit::Anywhere)
    int m_count = 0;
};
)");
    WriteFile(source / "Counter.cpp", "#include \"Counter.h\"\n");

    Editor::HotReload reload(m_context);
    reload.RequestCompile();
    auto start = std::chrono::steady_clock::now();
    do
    {
        reload.Update();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
    ASSERT_EQ(reload.GetState(), Editor::CompileState::Succeeded) << reload.GetStatusText();
    std::filesystem::path module = reload.GetModulePath();
    ASSERT_TRUE(std::filesystem::exists(module));
    auto moduleTime = std::filesystem::last_write_time(module);

    WriteFile(source / "Counter.cpp", "#include \"Counter.h\"\n\nint CounterValue() { return 1; }\n");
    reload.RequestCompile();
    reload.Update();
    ASSERT_TRUE(reload.IsCompiling());

    auto cancelStart = std::chrono::steady_clock::now();
    reload.Cancel();
    EXPECT_LT(std::chrono::steady_clock::now() - cancelStart, std::chrono::seconds(3));
    EXPECT_EQ(reload.GetState(), Editor::CompileState::Idle);
    EXPECT_EQ(reload.GetStatusText(), "Compile cancelled");
    EXPECT_EQ(std::filesystem::last_write_time(module), moduleTime);
    EXPECT_TRUE(reload.GetModule().IsLoaded());
    reload.OnProjectClosed();
}

TEST_F(ProjectFixture, ProjectsInNonAsciiFoldersRecompileAfterHeaderEdits)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    std::filesystem::path root = m_root / std::filesystem::path(u8"Skrabi\u0146\u0161 Andr\u00E9 & \u65E5\u672C");
    ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(root, "NonAscii")));
    ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(root)));
    std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    auto writeHeader = [&](const std::string& member)
    {
        WriteFile(scripts / "Traveller.h", "#pragma once\n\n#include \"Level/LevelObject.h\"\n\nDeimosClass()\nclass Traveller : public DeimosForge::Level::LevelObject\n{\n    DeimosBody()\npublic:\n    DeimosProperty(.edit = Edit::Anywhere)\n    int " + member + " = 0;\n};\n");
    };
    WriteFile(scripts / "Traveller.cpp", "#include \"Traveller.h\"\n");
    Editor::HotReload reload(m_context);
    for (const std::string& member : { std::string("m_first"), std::string("m_second") })
    {
        writeHeader(member);
        reload.RequestCompile();
        do
        {
            reload.Update();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        while (reload.IsCompiling());
        ASSERT_EQ(reload.GetState(), Editor::CompileState::Succeeded);
        const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find("Traveller");
        ASSERT_NE(type, nullptr);
        EXPECT_NE(type->FindProperty(member), nullptr);
    }
    reload.OnProjectClosed();
}

TEST_F(ProjectFixture, FailedReloadRestoresThePreviousModuleAndSaysSo)
{
    std::filesystem::path source = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    WriteFile(source / "Keeper.h", R"(#pragma once

#include "Level/LevelObject.h"

DeimosClass()
class Keeper : public DeimosForge::Level::LevelObject
{
    DeimosBody()
public:
    DeimosProperty(.edit = Edit::Anywhere)
    int m_value = 0;
};
)");
    WriteFile(source / "Keeper.cpp", "#include \"Keeper.h\"\n");

    Editor::HotReload reload(m_context);
    reload.RequestCompile();
    auto start = std::chrono::steady_clock::now();
    do
    {
        reload.Update();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
    ASSERT_EQ(reload.GetState(), Editor::CompileState::Succeeded) << reload.GetStatusText();
    Runtime::GameModule& module = reload.GetModule();
    std::filesystem::path previous = module.GetLoadedCopy();
    ASSERT_FALSE(previous.empty());

    std::filesystem::path corrupt = m_root / "Binaries" / ("Corrupt" + reload.GetModulePath().extension().string());
    WriteFile(corrupt, "not a library");
    Core::Log::Clear();
    Core::Result<void> reloaded = module.Reload(corrupt);
    ASSERT_FALSE(reloaded);
    EXPECT_FALSE(reloaded.GetError().GetText().empty());

    bool reportedRestore = false;
    Core::Log::ForEach([&](const Core::LogEntry& entry)
    {
        reportedRestore |= entry.message.find("the previous module was restored") != std::string::npos;
    });
    EXPECT_TRUE(reportedRestore);
    EXPECT_TRUE(module.IsLoaded());
    EXPECT_EQ(module.GetLoadedCopy(), previous);
    EXPECT_TRUE(std::filesystem::exists(module.GetLoadedCopy()));
    EXPECT_NE(Reflection::TypeRegistry::Find("Keeper"), nullptr);

    std::filesystem::remove(source / "Keeper.h");
    std::filesystem::remove(source / "Keeper.cpp");
    reload.RequestCompile();
    reload.Update();
    EXPECT_FALSE(module.IsLoaded());
    reload.OnProjectClosed();
}

TEST_F(ProjectFixture, VariantEditsReachPlacedCopiesAfterAReload)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    LevelObject* lamp = objects.CreateObject(LevelObject::StaticType(), "Lamp");
    ASSERT_TRUE(objects.AddComponent(*lamp, Rendering::Light::StaticType()));
    Core::Guid id = lamp->GetId();
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*lamp, "");
    std::filesystem::path library = m_root / "NotALibrary.dylib";
    WriteFile(library, "not a library");
    Runtime::GameModule module;
    ASSERT_FALSE(module.Reload(library));

    Level::Level editing;
    LevelObject* root = *Level::LevelSerializer::OpenAsset(editing, nullptr, variant);
    root->GetComponent<Rendering::Light>()->SetIntensity(9.0f);
    ASSERT_TRUE(Level::LevelSerializer::SaveAsset(*root, variant));
    LevelObject* placed = level->FindObject(id);
    EXPECT_FLOAT_EQ(placed->GetComponent<Rendering::Light>()->GetIntensity(), 9.0f);
    EXPECT_TRUE(Level::LevelSerializer::ComputeOverrides(*placed).empty());
}

TEST_F(ProjectFixture, LegacyProjectGameModeMovesIntoLevels)
{
    m_context.GetProjectService().CloseProject();
    std::filesystem::path projectFile = m_root / Runtime::Project::FileName;
    Serialization::JsonDocument project;
    ASSERT_TRUE(Serialization::LoadJsonFile(projectFile, project));
    Serialization::JsonValue legacy(rapidjson::kObjectType);
    legacy.AddMember("$type", "GameMode", project.GetAllocator());
    legacy.AddMember("m_playerCount", 3, project.GetAllocator());
    Serialization::SetMember(project, "gameMode", std::move(legacy), project.GetAllocator());
    Serialization::SetMember(project, "engineVersion", Serialization::MakeString("0.1.0", project.GetAllocator()), project.GetAllocator());
    ASSERT_TRUE(Serialization::SaveJsonFile(projectFile, project));

    Core::Result<std::filesystem::path> backup = Runtime::ProjectUpgrade::Upgrade(m_root);
    ASSERT_TRUE(Tests::Succeeded(backup));
    std::filesystem::remove_all(*backup);
    ASSERT_TRUE(Tests::Succeeded(m_context.GetProjectService().OpenProject(m_root)));
    const Serialization::JsonValue* entry = Framework::LevelGameplaySettings::FindEntry(m_context.GetLevelService().GetEditLevel()->GetSettings(), Framework::GameplaySlot::GameMode);
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(Framework::LevelGameplaySettings::GetClassName(*entry), "GameModeBase");
    const Serialization::JsonValue* settings = Framework::LevelGameplaySettings::FindObjectSettings(*entry);
    ASSERT_NE(settings, nullptr);
    EXPECT_EQ(Serialization::GetNumber(*settings, "m_playerCount", 0.0), 3.0);

    Serialization::JsonDocument saved;
    ASSERT_TRUE(Serialization::LoadJsonFile(projectFile, saved));
    EXPECT_FALSE(saved.HasMember("gameMode"));
}

TEST_F(ProjectFixture, GameCodeFromAnotherEngineBuildIsNotLoadedOrBuilt)
{
    Runtime::Project& project = m_context.GetProjectService().GetProject();
    WriteFile(project.GetScriptsDirectory() / "Spinner.cpp", "");
    ASSERT_TRUE(Core::FileSystem::WriteText(project.GetGameModulePath(), "not a library"));
    auto expectOutdated = [&]
    {
        Editor::HotReload reload(m_context);
        reload.OnProjectOpened();
        EXPECT_FALSE(reload.GetModule().IsLoaded());
        EXPECT_EQ(reload.GetStatusText(), Editor::Text(Editor::EditorText::GameCodeOutdated));

        std::filesystem::path output = Editor::GameBuilder::DefaultOutput(m_context);
        Core::Result<void, Editor::EditorError> built = Editor::GameBuilder::Build(m_context, output);
        ASSERT_FALSE(built);
        EXPECT_EQ(built.GetError().GetId(), Editor::EditorText::BuildNeedsCompile);
        EXPECT_FALSE(std::filesystem::exists(output));
    };

    ASSERT_TRUE(Core::FileSystem::WriteText(project.GetBinariesDirectory() / Editor::CompileCache::VersionFileName, Core::EngineVersion));
    expectOutdated();
    ASSERT_TRUE(Core::FileSystem::WriteText(project.GetBinariesDirectory() / Runtime::EngineStamp::FileName, "another build"));
    expectOutdated();
}

TEST_F(ProjectFixture, ScriptsThatWereNeverCompiledStopTheBuild)
{
    std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::CreateScript(scripts, "", "Spinner", Editor::ScriptTemplate::Component)));
    std::filesystem::path output = Editor::GameBuilder::DefaultOutput(m_context);
    Core::Result<void, Editor::EditorError> built = Editor::GameBuilder::Build(m_context, output);
    ASSERT_FALSE(built);
    EXPECT_EQ(built.GetError().GetId(), Editor::EditorText::BuildWithoutGameCode);
    EXPECT_FALSE(std::filesystem::exists(output));
}

TEST_F(ProjectFixture, LeavingWithUnsavedChangesAsksFirst)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Core::Guid asset = levels.GetEditLevel()->GetAsset();
    Editor::UnsavedChangesDialog dialog;
    int runs = 0;
    auto request = [&]
    {
        dialog.Request([&] { ++runs; levels.OpenLevel(asset); });
        dialog.Update(m_context);
    };

    request();
    EXPECT_EQ(runs, 1);
    EXPECT_FALSE(dialog.IsAsking());

    Core::Guid kept = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Kept")->GetId();
    request();
    EXPECT_TRUE(dialog.IsAsking());
    EXPECT_EQ(runs, 1);
    dialog.Choose(Editor::UnsavedChangesChoice::Cancel);
    dialog.Update(m_context);
    EXPECT_EQ(runs, 1);
    EXPECT_TRUE(levels.IsDirty());
    EXPECT_NE(levels.GetEditLevel()->FindObject(kept), nullptr);

    request();
    dialog.Choose(Editor::UnsavedChangesChoice::Save);
    dialog.Update(m_context);
    EXPECT_EQ(runs, 2);
    EXPECT_FALSE(levels.IsDirty());
    EXPECT_NE(levels.GetEditLevel()->FindObject(kept), nullptr);

    Core::Guid dropped = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Dropped")->GetId();
    request();
    dialog.Choose(Editor::UnsavedChangesChoice::Discard);
    dialog.Update(m_context);
    EXPECT_EQ(runs, 3);
    EXPECT_EQ(levels.GetEditLevel()->FindObject(dropped), nullptr);
    EXPECT_NE(levels.GetEditLevel()->FindObject(kept), nullptr);
}

TEST_F(ProjectFixture, LeavingStopsPlayModeAndStillAsks)
{
    Editor::PlaySession session(m_context);
    m_context.GetLevelService().SetPlaySession(&session);
    m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Edited");
    ASSERT_TRUE(session.Start());
    Editor::UnsavedChangesDialog dialog;
    int runs = 0;
    dialog.Request([&] { ++runs; });
    dialog.Update(m_context);
    EXPECT_FALSE(session.IsActive());
    EXPECT_TRUE(dialog.IsAsking());
    dialog.Choose(Editor::UnsavedChangesChoice::Save);
    dialog.Update(m_context);
    EXPECT_EQ(runs, 1);
    EXPECT_FALSE(m_context.GetLevelService().IsDirty());
    m_context.GetLevelService().SetPlaySession(nullptr);
}

TEST_F(ProjectFixture, FailedSaveCancelsLeaving)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Level::LevelCollection* collection = levels.GetEditLevel()->GetDefaultCollection();
    collection->SetDirty(true);
    collection->SetContent(Level::CollectionContent::Unreadable);
    Editor::UnsavedChangesDialog dialog;
    int runs = 0;
    dialog.Request([&] { ++runs; });
    dialog.Update(m_context);
    dialog.Choose(Editor::UnsavedChangesChoice::Save);
    dialog.Update(m_context);
    EXPECT_EQ(runs, 0);
    EXPECT_FALSE(dialog.IsAsking());
    EXPECT_TRUE(levels.IsDirty());
}

TEST_F(ProjectFixture, UnsavedLevelBehindTheObjectEditorIsNoticedAndSaved)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Core::Guid levelAsset = levels.GetEditLevel()->GetAsset();
    LevelObject* object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Source");
    Core::Guid id = object->GetId();
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*object, "");
    ASSERT_TRUE(variant.IsValid());
    ASSERT_TRUE(m_context.GetLevelObjectEditService().OpenLevelObjectEditor(variant));
    EXPECT_FALSE(levels.IsDirty());
    EXPECT_TRUE(levels.HasUnsavedChanges());
    EXPECT_TRUE(levels.SaveUnsavedChanges());
    EXPECT_FALSE(m_context.GetLevelObjectEditService().IsEditingLevelObject());
    EXPECT_FALSE(levels.HasUnsavedChanges());
    ASSERT_TRUE(levels.OpenLevel(levelAsset));
    EXPECT_NE(levels.GetEditLevel()->FindObject(id), nullptr);
}

TEST_F(ProjectFixture, ChildrenOfAPlacedInstanceCannotBeDeleted)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    LevelObject* crate = objects.CreateObject(LevelObject::StaticType(), "Crate");
    objects.CreateObject(LevelObject::StaticType(), "Lid", crate);
    Core::Guid crateId = crate->GetId();
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*crate, "");
    ASSERT_TRUE(variant.IsValid());
    Core::Guid lidId = level->FindObject(crateId)->GetChildren()[0]->GetId();

    m_context.GetSelectionService().Select(lidId);
    objects.DeleteSelection();
    EXPECT_NE(level->FindObject(lidId), nullptr);

    ASSERT_TRUE(m_context.GetLevelObjectEditService().OpenLevelObjectEditor(variant));
    Level::Level* edited = m_context.GetLevelService().GetEditLevel();
    LevelObject* root = edited->GetCollections().front()->GetRoots().front();
    m_context.GetSelectionService().Select(root->GetChildren()[0]->GetId());
    objects.DeleteSelection();
    EXPECT_TRUE(root->GetChildren().empty());
    m_context.GetLevelObjectEditService().CloseLevelObjectEditor(Editor::EditorChanges::Discard);

    m_context.GetSelectionService().Select(crateId);
    objects.DeleteSelection();
    EXPECT_EQ(level->FindObject(crateId), nullptr);
}

TEST_F(ProjectFixture, FailedCookStopsTheBuildAndKeepsThePreviousOne)
{
    WriteFile(m_root / "Assets" / "Broken.png", "not an image");
    std::filesystem::path output = Editor::GameBuilder::DefaultOutput(m_context);
    WriteFile(output / "Previous.txt", "previous build");
    Core::Result<void, Editor::EditorError> built = Editor::GameBuilder::Build(m_context, output);
    ASSERT_FALSE(built);
    EXPECT_EQ(built.GetError().GetId(), Editor::EditorText::CookFailed);
    EXPECT_NE(built.GetError().GetText().find("Broken.png"), std::string::npos);
    EXPECT_TRUE(std::filesystem::exists(output / "Previous.txt"));
}

TEST_F(ProjectFixture, GameCodeIsNotLoadedOrShippedOnceItsScriptsAreGone)
{
    Runtime::Project& project = m_context.GetProjectService().GetProject();
    WriteFile(project.GetGameModulePath(), "compiled earlier");
    ASSERT_TRUE(Runtime::EngineStamp::Write(project.GetBinariesDirectory()));
    Editor::HotReload reload(m_context);
    reload.OnProjectOpened();
    EXPECT_FALSE(reload.GetModule().IsLoaded());
    EXPECT_EQ(reload.GetStatusText(), Editor::Text(Editor::EditorText::NoGameCode));

    std::filesystem::path output = Editor::GameBuilder::DefaultOutput(m_context);
    WriteFile(output / "Previous.txt", "previous build");
    ASSERT_TRUE(Tests::Succeeded(Editor::GameBuilder::Build(m_context, output)));
    EXPECT_FALSE(std::filesystem::exists(output / "Previous.txt"));
    EXPECT_FALSE(std::filesystem::exists(Runtime::BuildLayout::GetGameModulePath(output, project.GetGameModuleName())));
    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(output.parent_path()), std::filesystem::directory_iterator()), 1);
}

#if defined(_WIN32)
TEST_F(ProjectFixture, ABuildThatCannotFinishKeepsThePreviousOne)
{
    std::filesystem::path output = Editor::GameBuilder::DefaultOutput(m_context);
    WriteFile(output / "Previous.txt", "previous build");
    std::ifstream running(output / "Previous.txt");
    Core::Result<void, Editor::EditorError> built = Editor::GameBuilder::Build(m_context, output);
    running.close();
    ASSERT_FALSE(built);
    EXPECT_EQ(built.GetError().GetId(), Editor::EditorText::BuildReplaceFailed);
    EXPECT_TRUE(std::filesystem::exists(output / "Previous.txt"));
    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(output.parent_path()), std::filesystem::directory_iterator()), 1);
}
#endif

TEST_F(ProjectFixture, ApplyingOverridesToAnAssetCanBeUndone)
{
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    LevelObject* lamp = objects.CreateObject(LevelObject::StaticType(), "Lamp");
    ASSERT_TRUE(objects.AddComponent(*lamp, Rendering::Light::StaticType()));
    Core::Guid id = lamp->GetId();
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*lamp, "");
    Core::Guid otherId = objects.InstantiateLevelObject(variant, { 5.0f, 0.0f, 0.0f })->GetId();
    auto intensity = [&](const Core::Guid& object) { return level->FindObject(object)->GetComponent<Rendering::Light>()->GetIntensity(); };
    auto isOverridden = [&] { return Level::LevelSerializer::IsPropertyOverridden(*level->FindObject(id), level->FindObject(id)->GetComponent<Rendering::Light>(), "m_intensity"); };
    float original = intensity(id);

    level->FindObject(id)->GetComponent<Rendering::Light>()->SetIntensity(9.0f);
    ASSERT_TRUE(isOverridden());
    ASSERT_TRUE(objects.ApplyAllToAsset(*level->FindObject(id)));
    EXPECT_FLOAT_EQ(intensity(otherId), 9.0f);
    EXPECT_FALSE(isOverridden());

    m_context.GetUndoService().Undo();
    EXPECT_FLOAT_EQ(intensity(otherId), original);
    EXPECT_FLOAT_EQ(intensity(id), 9.0f);
    EXPECT_TRUE(isOverridden());

    m_context.GetUndoService().Redo();
    EXPECT_FLOAT_EQ(intensity(otherId), 9.0f);
    EXPECT_FALSE(isOverridden());

    level->FindObject(otherId)->GetComponent<Rendering::Light>()->SetIntensity(4.0f);
    ASSERT_TRUE(Level::LevelSerializer::ApplyAllToAsset(*level->FindObject(otherId)));
    m_context.GetUndoService().Undo();
    EXPECT_FLOAT_EQ(intensity(otherId), 4.0f) << "a later change to the asset must not be overwritten";
}

TEST_F(ProjectFixture, BuildSavesTheLevelBehindTheObjectEditor)
{
    LevelObject* object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Source");
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*object, "");
    ASSERT_TRUE(m_context.GetLevelObjectEditService().OpenLevelObjectEditor(variant));
    ASSERT_TRUE(m_context.GetLevelService().HasUnsavedChanges());
    ASSERT_TRUE(Tests::Succeeded(Editor::GameBuilder::Build(m_context, Editor::GameBuilder::DefaultOutput(m_context))));
    EXPECT_FALSE(m_context.GetLevelService().HasUnsavedChanges());
}

TEST_F(ProjectFixture, ScriptsChangedAfterCompilingStopTheBuild)
{
    Runtime::Project& project = m_context.GetProjectService().GetProject();
    std::filesystem::path module = project.GetGameModulePath();
    std::filesystem::path scripts = project.GetScriptsDirectory();
    WriteFile(scripts / "Enemies" / "Spinner.cpp", "");
    WriteFile(scripts / "Enemies" / "Walker.cpp", "");
    WriteFile(module, "compiled");
    ASSERT_TRUE(Runtime::EngineStamp::Write(module.parent_path()));
    auto compileNow = [&] { std::filesystem::last_write_time(module, std::filesystem::file_time_type::clock::now()); };
    compileNow();
    EXPECT_TRUE(Runtime::GameSources::IsModuleCurrent(project));

    std::filesystem::last_write_time(scripts / "Enemies" / "Spinner.cpp", std::filesystem::file_time_type::clock::now() + std::chrono::seconds(1));
    EXPECT_FALSE(Runtime::GameSources::IsModuleCurrent(project));
    Core::Result<void, Editor::EditorError> built = Editor::GameBuilder::Build(m_context, Editor::GameBuilder::DefaultOutput(m_context));
    ASSERT_FALSE(built);
    EXPECT_EQ(built.GetError().GetId(), Editor::EditorText::BuildWithUncompiledChanges);

    std::filesystem::remove(scripts / "Enemies" / "Spinner.cpp");
    std::filesystem::last_write_time(module, std::filesystem::last_write_time(scripts / "Enemies") - std::chrono::seconds(1));
    EXPECT_FALSE(Runtime::GameSources::IsModuleCurrent(project)) << "a deleted script counts as a change";
}

TEST_F(ProjectFixture, ChangesInPackagesCountAsChangedScripts)
{
    std::filesystem::path package = m_root / "Shared" / "Dialogue";
    std::filesystem::path source = package / "Source" / "Dialogue.cpp";
    std::filesystem::path feature = package / "Features" / "Voices" / "Source" / "Voices.cpp";
    WriteFile(source, "");
    WriteFile(feature, "");
    Runtime::ProjectPackage dialogue{ .name = "Dialogue", .source = Runtime::PackageSource::Folder, .path = "Shared/Dialogue", .version = "1.0.0" };
    ASSERT_TRUE(Tests::Succeeded(Runtime::ProjectPackages({ dialogue }).Save(m_root)));
    Runtime::Project project;
    ASSERT_TRUE(Tests::Succeeded(project.Open(m_root)));
    EXPECT_TRUE(Runtime::GameSources::HasSources(project)) << "a package has code although the project has no scripts";

    WriteFile(project.GetGameModulePath(), "compiled");
    auto later = std::filesystem::file_time_type::clock::now() + std::chrono::seconds(1);
    std::filesystem::last_write_time(feature, later);
    EXPECT_TRUE(Runtime::GameSources::IsModuleCurrent(project)) << "the feature is off";
    for (const std::filesystem::path& changed : { source, m_root / "Packages.json" })
    {
        auto original = std::filesystem::last_write_time(changed);
        std::filesystem::last_write_time(changed, later);
        EXPECT_FALSE(Runtime::GameSources::IsModuleCurrent(project)) << changed;
        std::filesystem::last_write_time(changed, original);
    }
    dialogue.features = { "Voices" };
    ASSERT_TRUE(Tests::Succeeded(Runtime::ProjectPackages({ dialogue }).Save(m_root)));
    ASSERT_TRUE(Tests::Succeeded(project.Open(m_root)));
    std::filesystem::last_write_time(project.GetGameModulePath(), std::filesystem::file_time_type::clock::now());
    EXPECT_FALSE(Runtime::GameSources::IsModuleCurrent(project)) << "the feature is on";
}

TEST_F(ProjectFixture, ChildrenFromATemplateCannotBeDeletedInItsVariant)
{
    LevelObject* source = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Base");
    m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Part", source);
    Core::Guid templateAsset = m_context.GetAssetCreationService().CreateTemplateAsset(source, "");
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantFromTemplate(templateAsset);
    ASSERT_TRUE(m_context.GetLevelObjectEditService().OpenLevelObjectEditor(variant));
    LevelObject* root = m_context.GetLevelService().GetEditLevel()->GetCollections().front()->GetRoots().front();
    ASSERT_EQ(root->GetChildren().size(), 1u);
    m_context.GetSelectionService().Select(root->GetChildren()[0]->GetId());
    m_context.GetObjectEditService().DeleteSelection();
    EXPECT_EQ(root->GetChildren().size(), 1u);
}

TEST_F(ProjectFixture, AssetThatCannotBeTrashedKeepsItsMeta)
{
    WriteFile(m_root / "Assets" / "Style.css", "a {}");
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    database.Refresh();
    Core::Guid asset = database.FindRecordByPath("Style.css")->guid;
    std::filesystem::remove(m_root / "Assets" / "Style.css");
    Core::Result<void> deleted = Editor::AssetActions::Delete(asset);
    ASSERT_FALSE(deleted);
    EXPECT_EQ(deleted.GetError().GetId(), Core::EngineText::TrashFailed);
    EXPECT_TRUE(std::filesystem::exists(m_root / "Assets" / "Style.css.meta"));
}

TEST_F(ProjectFixture, RenamingAnAssetCannotMoveItOutOfItsFolder)
{
    WriteFile(m_root / "Assets" / "Style.css", "a {}");
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    database.Refresh();
    for (const char* name : { "../Escaped", "Sub/Style", "a\\b", "bad:name", "" })
    {
        Editor::AssetActions::CommitRename(*database.FindRecordByPath("Style.css"), name);
        ASSERT_NE(database.FindRecordByPath("Style.css"), nullptr) << name;
    }
    EXPECT_FALSE(std::filesystem::exists(m_root / "Escaped.css"));
    Editor::AssetActions::CommitRename(*database.FindRecordByPath("Style.css"), "STYLE");
    EXPECT_NE(database.FindRecordByPath("STYLE.css"), nullptr);
}

TEST_F(ProjectFixture, UndoingAChangeToAnInstanceChildKeepsItPartOfTheInstance)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    LevelObject* tower = objects.CreateObject(LevelObject::StaticType(), "Tower");
    Core::Guid towerId = tower->GetId();
    objects.CreateObject(LevelObject::StaticType(), "Barrel", tower);
    ASSERT_TRUE(m_context.GetAssetCreationService().CreateVariantAsset(*levels.GetEditLevel()->FindObject(towerId), "").IsValid());
    LevelObject* barrel = levels.GetEditLevel()->FindObject(towerId)->GetChildren()[0];
    Core::Guid barrelId = barrel->GetId();
    Core::Guid sourceId = barrel->GetLink().sourceId;
    Serialization::JsonDocument before;
    Editor::ObjectEditService::Snapshot(*barrel, before);
    barrel->SetName("Changed");
    m_context.GetUndoService().RecordObjectChange(barrelId, before, "Rename");
    m_context.GetUndoService().Undo();

    barrel = levels.GetEditLevel()->FindObject(barrelId);
    ASSERT_NE(barrel, nullptr);
    EXPECT_EQ(barrel->GetName(), "Barrel");
    EXPECT_EQ(barrel->GetLink().sourceId, sourceId);
    EXPECT_EQ(barrel->GetLinkRoot(), levels.GetEditLevel()->FindObject(towerId));
    Core::Guid asset = levels.GetEditLevel()->GetAsset();
    ASSERT_TRUE(levels.SaveLevel());
    ASSERT_TRUE(levels.OpenLevel(asset));
    ASSERT_EQ(levels.GetEditLevel()->FindObject(towerId)->GetChildren().size(), 1u);
    EXPECT_EQ(levels.GetEditLevel()->FindObject(towerId)->GetChildren()[0]->GetId(), barrelId);
}

TEST_F(ProjectFixture, UndoingADeletionRestoresTheOrderOfSiblings)
{
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* group = objects.CreateObject(LevelObject::StaticType(), "Group");
    Core::Guid groupId = group->GetId();
    std::vector<Core::Guid> before;
    for (const char* name : { "A", "B", "C", "D" })
    {
        before.push_back(objects.CreateObject(LevelObject::StaticType(), name, group)->GetId());
    }
    Editor::SelectionService& selection = m_context.GetSelectionService();
    selection.SetSelection({ before[2], before[0], before[1] });
    objects.DeleteSelection();
    ASSERT_EQ(level->FindObject(groupId)->GetChildren().size(), 1u);
    m_context.GetUndoService().Undo();
    std::vector<Core::Guid> after;
    for (const LevelObject* child : level->FindObject(groupId)->GetChildren())
    {
        after.push_back(child->GetId());
    }
    EXPECT_EQ(after, before);
}

TEST_F(ProjectFixture, UndoingAReparentRestoresTheExactLocalTransform)
{
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* parent = objects.CreateObject(LevelObject::StaticType(), "Parent");
    parent->GetTransform().SetLocalScale({ 3.0f, 0.5f, 2.0f });
    LevelObject* child = objects.CreateObject(LevelObject::StaticType(), "Child", parent);
    child->GetTransform().SetLocalPosition({ 1.0f, 2.0f, 3.0f });
    child->GetTransform().SetLocalRotation(Math::Quaternion::Euler(30.0f, 45.0f, 10.0f));
    child->GetTransform().SetLocalScale({ 1.0f, 2.0f, 1.0f });
    Math::Vector3 position = child->GetTransform().GetLocalPosition();
    Math::Vector3 scale = child->GetTransform().GetLocalScale();
    Core::Guid childId = child->GetId();
    objects.Reparent(*child, nullptr, nullptr, std::nullopt);
    m_context.GetUndoService().Undo();
    child = level->FindObject(childId);
    ASSERT_NE(child->GetParent(), nullptr);
    EXPECT_EQ(child->GetTransform().GetLocalPosition(), position);
    EXPECT_EQ(child->GetTransform().GetLocalScale(), scale);
}

TEST_F(ProjectFixture, AGizmoDragIsRecordedEvenWhenItsObjectIsDeselected)
{
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* object = objects.CreateObject(LevelObject::StaticType(), "Dragged");
    Core::Guid id = object->GetId();
    LevelObject* other = objects.CreateObject(LevelObject::StaticType(), "Other");
    Editor::GizmoEdit edit;
    EXPECT_FALSE(edit.IsEditing(object));
    edit.Begin(*object, Editor::GizmoOperation::Translate);
    EXPECT_TRUE(edit.IsEditing(object));
    EXPECT_FALSE(edit.IsEditing(other));
    EXPECT_FALSE(edit.IsEditing(nullptr));
    object->GetTransform().SetLocalPosition({ 5.0f, 0.0f, 0.0f });
    m_context.GetSelectionService().ClearSelection();
    edit.Finish(m_context);
    EXPECT_FALSE(edit.IsActive());
    edit.Finish(m_context);
    m_context.GetUndoService().Undo();
    ASSERT_NE(level->FindObject(id), nullptr);
    EXPECT_EQ(level->FindObject(id)->GetTransform().GetLocalPosition(), Math::Vector3());
}

TEST_F(ProjectFixture, ASingleNodeModelKeepsItsNodeTransform)
{
    const char* fileName = "blender_279_uv_sets_7400_binary.fbx";
    std::filesystem::copy_file(std::filesystem::path(DEIMOS_UFBX_DATA_DIR) / fileName, m_root / "Assets" / fileName);
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    database.Refresh();
    Core::Guid asset = database.FindRecordByPath(fileName)->guid;
    auto model = database.Load<Geometry::ModelAsset>(asset);
    ASSERT_TRUE(Tests::Succeeded(model));
    ASSERT_EQ(model->GetNodes().size(), 1u);
    const Geometry::ModelNode& node = model->GetNodes()[0];
    Math::Vector3 spawn(1.0f, 2.0f, 3.0f);
    LevelObject* object = m_context.GetObjectEditService().CreateModelObject(asset, "Model", spawn);
    EXPECT_EQ(object->GetTransform().GetLocalPosition(), spawn + node.position);
    EXPECT_EQ(object->GetTransform().GetLocalScale(), node.scale);
    EXPECT_NEAR(object->GetTransform().GetLocalRotation().x, node.rotation.x, 0.001f);
    EXPECT_NEAR(object->GetTransform().GetLocalRotation().w, node.rotation.w, 0.001f);
}

TEST_F(ProjectFixture, RebuildingKeepsAddedFilesAndDropsStaleOnes)
{
    WriteFile(m_root / "Assets" / "Style.css", "a {}");
    WriteFile(m_root / "Assets" / "Gone.css", "a {}");
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    database.Refresh();
    Core::Guid kept = database.FindRecordByPath("Style.css")->guid;
    Core::Guid gone = database.FindRecordByPath("Gone.css")->guid;
    std::filesystem::path output = Editor::GameBuilder::DefaultOutput(m_context);
    std::filesystem::path cooked = Runtime::BuildLayout::GetCookedDirectory(output);
    ASSERT_TRUE(Tests::Succeeded(Editor::GameBuilder::Build(m_context, output)));
    EXPECT_TRUE(std::filesystem::exists(cooked / (gone.ToString() + Assets::AssetDatabase::CookedExtension)));

    WriteFile(output / Runtime::BuildLayout::CrashLogFileName, "crashed");
    WriteFile(output / "Saves" / "Slot1.json", "{}");
    std::filesystem::remove(m_root / "Assets" / "Gone.css");
    std::filesystem::remove(m_root / "Assets" / "Gone.css.meta");
    database.Refresh();
    WriteFile(database.GetCookedDirectory() / (gone.ToString() + Assets::AssetDatabase::CookedExtension), "stale");
    ASSERT_TRUE(Tests::Succeeded(Editor::GameBuilder::Build(m_context, output)));
    EXPECT_EQ(*Core::FileSystem::ReadText(output / Runtime::BuildLayout::CrashLogFileName), "crashed");
    EXPECT_TRUE(std::filesystem::exists(output / "Saves" / "Slot1.json"));
    EXPECT_TRUE(std::filesystem::exists(cooked / (kept.ToString() + Assets::AssetDatabase::CookedExtension)));
    EXPECT_FALSE(std::filesystem::exists(cooked / (gone.ToString() + Assets::AssetDatabase::CookedExtension)));
}

#if defined(_WIN32)
TEST_F(ProjectFixture, AVariantThatCannotBeSavedStaysOpen)
{
    LevelObject* object = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Source");
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*object, "");
    Core::Guid other = m_context.GetAssetCreationService().CreateVariantAsset(*m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Other"), "");
    Editor::LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
    ASSERT_TRUE(editing.OpenLevelObjectEditor(variant));
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* edited = level->FindObjectByName("Source");
    ASSERT_NE(edited, nullptr);
    edited->SetName("Edited");
    editing.MarkDirty();
    std::filesystem::path file = Assets::AssetDatabase::Get().GetAbsolutePath(*Assets::AssetDatabase::Get().FindRecord(variant));
    {
        std::ifstream locked(file);
        EXPECT_FALSE(editing.CloseLevelObjectEditor(Editor::EditorChanges::Save));
        EXPECT_FALSE(editing.OpenLevelObjectEditor(other));
        ASSERT_TRUE(editing.IsEditingLevelObject());
        EXPECT_EQ(m_context.GetLevelService().GetEditLevel(), level);
        EXPECT_NE(level->FindObjectByName("Edited"), nullptr);
    }
    EXPECT_TRUE(editing.CloseLevelObjectEditor(Editor::EditorChanges::Save));
    EXPECT_FALSE(editing.IsEditingLevelObject());
    EXPECT_NE(Core::FileSystem::ReadText(file)->find("Edited"), std::string::npos);
}
#endif

TEST_F(ProjectFixture, ScriptSubsystemsSurviveAReload)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    WriteFile(scripts / "Tracker.h", R"(#pragma once

#include "Level/Level.h"

DeimosClass()
class Tracker : public DeimosForge::Level::LevelSubsystem
{
    DeimosBody()
public:
    using LevelSubsystem::LevelSubsystem;

    void OnComponentAdded(DeimosForge::Level::LevelObjectComponent& component) override;
    void OnComponentRemoved(DeimosForge::Level::LevelObjectComponent& component) override;

    DeimosProperty(.edit = Edit::Anywhere)
    int m_components = 0;

    DeimosProperty(.edit = Edit::Anywhere)
    int m_score = 0;
};
)");
    std::string source = R"(#include "Tracker.h"

void Tracker::OnComponentAdded(DeimosForge::Level::LevelObjectComponent&)
{
    m_components += 1;
}

void Tracker::OnComponentRemoved(DeimosForge::Level::LevelObjectComponent&)
{
    m_components -= 1;
}

static const bool s_isRegistered = (DeimosForge::Level::LevelSubsystemRegistry::Register<Tracker>(), true);
)";
    WriteFile(scripts / "Tracker.cpp", source);
    Editor::HotReload reload(m_context);
    auto compile = [&]()
    {
        reload.RequestCompile();
        auto start = std::chrono::steady_clock::now();
        do
        {
            reload.Update();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
        return reload.GetState() == Editor::CompileState::Succeeded;
    };
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    ASSERT_TRUE(m_context.GetLevelService().NewLevel("Levels/Tracked.level"));
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    auto findTracker = [&]() -> Level::LevelSubsystem*
    {
        auto it = std::ranges::find_if(level->GetSubsystems(), [](const auto& subsystem) { return subsystem->GetType().GetName() == "Tracker"; });
        return it == level->GetSubsystems().end() ? nullptr : it->get();
    };
    auto value = [](Level::LevelSubsystem& tracker, const char* name) -> int& { return tracker.GetType().FindProperty(name)->GetValue<int>(&tracker); };
    ASSERT_NE(findTracker(), nullptr);
    LevelObject* lamp = *level->CreateObject(LevelObject::StaticType());
    ASSERT_TRUE(lamp->AddComponent(Rendering::Light::StaticType()));
    int components = value(*findTracker(), "m_components");
    EXPECT_GT(components, 0);
    value(*findTracker(), "m_score") = 7;

    WriteFile(scripts / "Tracker.cpp", source + "\n");
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    ASSERT_NE(findTracker(), nullptr);
    EXPECT_EQ(findTracker()->GetType().GetModuleName(), reload.GetModule().GetName());
    EXPECT_EQ(value(*findTracker(), "m_score"), 7);
    EXPECT_EQ(value(*findTracker(), "m_components"), components);

    reload.OnProjectClosed();
    EXPECT_EQ(findTracker(), nullptr);
}

TEST_F(ProjectFixture, ScriptsThatComeBackRestoreTheirObjects)
{
    if (Editor::Toolchain::FindCMake().empty())
    {
        GTEST_SKIP() << "CMake is not available";
    }
    std::filesystem::path scripts = m_context.GetProjectService().GetProject().GetScriptsDirectory();
    for (const char* name : { "Keeper", "Visitor" })
    {
        ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::CreateScript(scripts, "", name, Editor::ScriptTemplate::LevelObject)));
    }
    Editor::HotReload reload(m_context);
    auto compile = [&]()
    {
        reload.RequestCompile();
        auto start = std::chrono::steady_clock::now();
        do
        {
            reload.Update();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        } while ((reload.IsCompiling() || reload.GetState() == Editor::CompileState::Idle) && std::chrono::steady_clock::now() - start < std::chrono::minutes(5));
        return reload.GetState() == Editor::CompileState::Succeeded;
    };
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    Level::Level* level = m_context.GetLevelService().GetEditLevel();
    LevelObject* visitor = *level->CreateObject(*Reflection::TypeRegistry::Find("Visitor"));
    Core::Guid parentId = visitor->GetId();
    Core::Guid childId = (*level->CreateObject(*Reflection::TypeRegistry::Find("Visitor"), nullptr, visitor))->GetId();
    visitor->GetTransform().SetLocalPosition({ 7.0f, 0.0f, 0.0f });

    std::filesystem::path away = m_root / "Away";
    std::filesystem::create_directories(away);
    for (const char* file : { "Visitor.h", "Visitor.cpp" })
    {
        std::filesystem::rename(scripts / file, away / file);
    }
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    ASSERT_NE(level->FindObject(parentId), nullptr);
    EXPECT_EQ(level->FindObject(parentId)->GetMissingTypeName(), "Visitor");
    for (const char* file : { "Visitor.h", "Visitor.cpp" })
    {
        std::filesystem::rename(away / file, scripts / file);
        std::filesystem::last_write_time(scripts / file, std::filesystem::file_time_type::clock::now());
    }
    ASSERT_TRUE(compile()) << reload.GetStatusText();
    LevelObject* restored = level->FindObject(parentId);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->GetType().GetName(), "Visitor");
    EXPECT_TRUE(restored->GetMissingTypeName().empty());
    EXPECT_FLOAT_EQ(restored->GetTransform().GetLocalPosition().x, 7.0f);
    ASSERT_EQ(restored->GetChildren().size(), 1u);
    EXPECT_EQ(restored->GetChildren()[0], level->FindObject(childId));
    EXPECT_EQ(restored->GetChildren()[0]->GetType().GetName(), "Visitor");
    level->DestroyObjectImmediate(restored);
}

TEST_F(ProjectFixture, GameplaySettingsAreUndoable)
{
    using Framework::GameplaySlot;
    using Framework::LevelGameplaySettings;
    Editor::LevelService& levels = m_context.GetLevelService();
    Serialization::JsonDocument& settings = levels.GetEditLevel()->GetSettings();
    Editor::UndoService& undo = m_context.GetUndoService();
    LevelGameplaySettings::GetOrCreateEntry(settings, GameplaySlot::GameMode);
    auto className = [&] { return LevelGameplaySettings::GetClassName(*LevelGameplaySettings::FindEntry(settings, GameplaySlot::GameMode)); };
    std::string original = className();
    Serialization::JsonDocument before;
    before.CopyFrom(settings, before.GetAllocator());
    undo.RecordLevelSettingsChange(before);
    EXPECT_FALSE(undo.GetUndo().CanUndo());

    LevelGameplaySettings::SetClassName(settings[LevelGameplaySettings::GetKey(GameplaySlot::GameMode)], "CustomGameMode", settings.GetAllocator());
    undo.RecordLevelSettingsChange(before);
    ASSERT_TRUE(levels.SaveLevel());
    undo.Undo();
    EXPECT_EQ(className(), original);
    EXPECT_TRUE(levels.IsDirty());
    undo.Redo();
    EXPECT_EQ(className(), "CustomGameMode");
}

TEST_F(ProjectFixture, CollectionEditsAreUndoable)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Editor::CollectionEditService& editing = m_context.GetCollectionEditService();
    Editor::UndoService& undo = m_context.GetUndoService();
    Level::Level* level = levels.GetEditLevel();
    auto names = [&]
    {
        std::vector<std::string> result;
        for (const auto& collection : level->GetCollections())
        {
            result.push_back(collection->GetName());
        }
        return result;
    };
    std::string main = level->GetCollections()[0]->GetName();
    Core::Guid early = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Early")->GetId();

    Level::LevelCollection* cave = editing.Create();
    ASSERT_NE(cave, nullptr);
    editing.Rename(*cave, "Cave");
    Core::Guid caveAsset = cave->GetAsset();
    editing.Rename(*editing.Create(), "Tower");
    levels.SetActiveCollection(cave);
    Core::Guid torch = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Torch")->GetId();
    ASSERT_EQ(level->FindObject(torch)->GetCollection(), cave);
    ASSERT_TRUE(editing.Remove(*cave));
    EXPECT_EQ(names(), (std::vector<std::string>{ main, "Tower" }));
    EXPECT_EQ(level->FindObject(torch), nullptr);
    EXPECT_FALSE(editing.Remove(*cave));

    undo.Undo();
    EXPECT_EQ(names(), (std::vector<std::string>{ main, "Cave", "Tower" }));
    ASSERT_NE(level->FindObject(torch), nullptr);
    EXPECT_EQ(level->FindObject(torch)->GetCollection(), level->GetCollections()[1].get());
    EXPECT_EQ(level->GetCollections()[1]->GetAsset(), caveAsset);
    undo.Redo();
    EXPECT_EQ(names(), (std::vector<std::string>{ main, "Tower" }));
    undo.Undo();

    while (undo.GetUndo().CanUndo())
    {
        undo.Undo();
    }
    EXPECT_EQ(names(), std::vector<std::string>{ main });
    EXPECT_EQ(level->FindObject(early), nullptr);
    while (undo.GetUndo().CanRedo())
    {
        undo.Redo();
    }
    EXPECT_EQ(names(), (std::vector<std::string>{ main, "Tower" }));
    EXPECT_NE(level->FindObject(early), nullptr);

    ASSERT_NE(editing.AddExisting(caveAsset), nullptr);
    EXPECT_NE(level->FindObject(torch), nullptr);
    EXPECT_EQ(editing.AddExisting(caveAsset), nullptr);
    undo.Undo();
    EXPECT_EQ(level->FindObject(torch), nullptr);
    undo.Redo();
    ASSERT_NE(level->FindObject(torch), nullptr);
    Core::Guid asset = level->GetAsset();
    ASSERT_TRUE(levels.SaveLevel());
    ASSERT_TRUE(levels.OpenLevel(asset));
    level = levels.GetEditLevel();
    EXPECT_EQ(names(), (std::vector<std::string>{ main, "Tower", "Cave" }));
    EXPECT_NE(level->FindObject(torch), nullptr);
}

TEST_F(ProjectFixture, RedoingTheRemovalOfACollectionKeepsItsObjects)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Editor::CollectionEditService& editing = m_context.GetCollectionEditService();
    Editor::UndoService& undo = m_context.GetUndoService();
    Level::LevelCollection* cave = editing.Create();
    ASSERT_NE(cave, nullptr);
    Core::Guid asset = cave->GetAsset();
    levels.SetActiveCollection(cave);
    Core::Guid torch = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Torch")->GetId();
    ASSERT_TRUE(editing.Remove(*cave));
    undo.Undo();
    undo.Undo();
    ASSERT_TRUE(levels.SaveLevel());
    undo.Redo();
    undo.Redo();
    ASSERT_EQ(levels.GetEditLevel()->FindCollection(asset), nullptr);
    ASSERT_TRUE(levels.SaveLevel());

    ASSERT_NE(editing.AddExisting(asset), nullptr);
    EXPECT_NE(levels.GetEditLevel()->FindObject(torch), nullptr);
}

TEST_F(ProjectFixture, ADuplicatedLevelIsIndependentOfTheOriginal)
{
    Editor::LevelService& levels = m_context.GetLevelService();
    Core::Guid original = levels.GetEditLevel()->GetAsset();
    size_t objects = levels.GetEditLevel()->GetObjects().size();
    Core::Guid copy = LevelSerializer::DuplicateAsset(original);
    ASSERT_TRUE(copy.IsValid());
    ASSERT_TRUE(levels.OpenLevel(copy));
    EXPECT_EQ(levels.GetEditLevel()->GetObjects().size(), objects);
    m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "OnlyInCopy");
    ASSERT_TRUE(levels.SaveLevel());

    ASSERT_TRUE(levels.OpenLevel(original));
    EXPECT_EQ(levels.GetEditLevel()->FindObjectByName("OnlyInCopy"), nullptr);
    ASSERT_TRUE(levels.OpenLevel(copy));
    EXPECT_NE(levels.GetEditLevel()->FindObjectByName("OnlyInCopy"), nullptr);
}

TEST_F(ProjectFixture, LevelsInADuplicatedFolderUseTheCopiedCollections)
{
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    Editor::LevelService& levels = m_context.GetLevelService();
    Core::Guid original = levels.GetEditLevel()->GetAsset();
    Core::Guid lost = m_context.GetCollectionEditService().Create()->GetAsset();
    ASSERT_TRUE(levels.SaveLevel());
    std::filesystem::path lostFile = database.GetAbsolutePath(*database.FindRecord(lost));
    std::filesystem::remove(lostFile);
    std::filesystem::remove(database.MetaPathFor(lostFile));
    database.Refresh();
    std::string levelPath = database.FindRecord(original)->path;
    std::string folder = std::filesystem::path(levelPath).parent_path().generic_string();
    size_t collections = database.GetRecords(Assets::AssetType::LevelCollection).size();

    Core::Guid folderCopy = LevelSerializer::DuplicateAsset(database.FindRecordByPath(folder)->guid);
    ASSERT_TRUE(folderCopy.IsValid());
    std::string copyFolder = database.FindRecord(folderCopy)->path;
    EXPECT_EQ(database.GetRecords(Assets::AssetType::LevelCollection).size(), collections * 2);
    const Assets::AssetRecord* copied = database.FindRecordByPath(copyFolder + levelPath.substr(folder.size()));
    ASSERT_NE(copied, nullptr);
    ASSERT_TRUE(levels.OpenLevel(copied->guid));
    const auto& loaded = levels.GetEditLevel()->GetCollections();
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_TRUE(database.FindRecord(loaded[0]->GetAsset())->path.starts_with(copyFolder + "/"));
    EXPECT_EQ(loaded[1]->GetAsset(), lost);
}

TEST_F(ProjectFixture, ObjectsMadeWhileEditingAVariantBelongToItsRoot)
{
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    Editor::LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
    Core::Guid nested = m_context.GetAssetCreationService().CreateVariantAsset(*objects.CreateObject(LevelObject::StaticType(), "Nested"), "");
    LevelObject* source = objects.CreateObject(LevelObject::StaticType(), "Source");
    objects.CreateObject(LevelObject::StaticType(), "Lid", source);
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*source, "");
    ASSERT_TRUE(editing.OpenLevelObjectEditor(variant));
    LevelObject* root = editing.GetEditedRoot();
    ASSERT_NE(root, nullptr);

    objects.CreateObject(LevelObject::StaticType(), "Empty");
    m_context.GetUndoService().Undo();
    EXPECT_EQ(root->GetChildren().size(), 1u);
    m_context.GetUndoService().Redo();
    objects.CreateModelObject(Rendering::BuiltinAssets::Cube(), "Cube", {});
    objects.CreateSpriteObject({}, "Sprite", {});
    objects.CreateTilemapObject("Tiles", {});
    objects.CreateLight(Rendering::LightType::Point);
    objects.InstantiateLevelObject(nested, {});
    LevelObject* lid = root->GetChildren()[0];
    ASSERT_EQ(lid->GetName(), "Lid");
    objects.Reparent(*lid, nullptr, root->GetCollection(), std::nullopt);
    EXPECT_EQ(root->GetChildren().back(), lid);
    objects.Reparent(*lid, nullptr, root->GetCollection(), root->GetSiblingIndex());
    EXPECT_EQ(root->GetChildren().front(), lid);
    objects.Reparent(*root, nullptr, root->GetCollection(), std::nullopt);
    ASSERT_EQ(root->GetCollection()->GetRoots(), std::vector<LevelObject*>{ root });

    ASSERT_TRUE(editing.SaveLevelObjectEditor());
    ASSERT_TRUE(editing.CloseLevelObjectEditor(Editor::EditorChanges::Discard));
    ASSERT_TRUE(editing.OpenLevelObjectEditor(variant));
    root = editing.GetEditedRoot();
    EXPECT_EQ(root->GetName(), "Source");
    std::vector<std::string> names;
    for (const LevelObject* child : root->GetChildren())
    {
        names.push_back(child->GetName());
    }
    EXPECT_EQ(names, (std::vector<std::string>{ "Lid", "Empty", "Cube", "Sprite", "Tiles", "Point Light", "Nested" }));
}

TEST_F(ProjectFixture, EditsToAnInstanceSurviveWhileItsVariantIsMissing)
{
    Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
    Editor::LevelService& levels = m_context.GetLevelService();
    Editor::ObjectEditService& objects = m_context.GetObjectEditService();
    Core::Guid level = levels.GetEditLevel()->GetAsset();
    LevelObject* source = objects.CreateObject(LevelObject::StaticType(), "Source");
    objects.CreateObject(LevelObject::StaticType(), "Lid", source);
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*source, "");
    LevelObject* instance = objects.InstantiateLevelObject(variant, { 1, 2, 3 });
    Core::Guid id = instance->GetId();
    instance->GetChildren()[0]->SetName("Changed Lid");
    objects.CreateObject(LevelObject::StaticType(), "On Lid", instance->GetChildren()[0]);
    ASSERT_TRUE(levels.SaveLevel());

    std::filesystem::path file = database.GetAbsolutePath(*database.FindRecord(variant));
    std::filesystem::path meta = database.MetaPathFor(file);
    std::filesystem::rename(file, m_root / "Away");
    std::filesystem::rename(meta, m_root / "Away.meta");
    database.Refresh();
    ASSERT_TRUE(levels.OpenLevel(level));
    LevelObject* placeholder = levels.GetEditLevel()->FindObject(id);
    ASSERT_NE(placeholder, nullptr);
    ASSERT_FALSE(placeholder->GetMissingTypeName().empty());
    EXPECT_FALSE(objects.AddComponent(*placeholder, Rendering::Light::StaticType()));
    placeholder->SetName("Renamed");
    placeholder->SetActive(false);
    placeholder->GetTransform().SetLocalPosition({ 7, 8, 9 });
    Core::Guid added = objects.CreateObject(LevelObject::StaticType(), "Added", placeholder)->GetId();
    ASSERT_TRUE(levels.SaveLevel());

    ASSERT_TRUE(levels.OpenLevel(level));
    placeholder = levels.GetEditLevel()->FindObject(id);
    ASSERT_NE(placeholder, nullptr);
    EXPECT_EQ(placeholder->GetName(), "Renamed");
    EXPECT_FALSE(placeholder->IsActiveSelf());
    ASSERT_NE(levels.GetEditLevel()->FindObject(added), nullptr);
    EXPECT_EQ(levels.GetEditLevel()->FindObject(added)->GetParent(), placeholder);
    ASSERT_TRUE(levels.SaveLevel());

    std::filesystem::rename(m_root / "Away", file);
    std::filesystem::rename(m_root / "Away.meta", meta);
    database.Refresh();
    ASSERT_TRUE(levels.OpenLevel(level));
    LevelObject* returned = levels.GetEditLevel()->FindObject(id);
    ASSERT_NE(returned, nullptr);
    EXPECT_TRUE(returned->GetMissingTypeName().empty());
    EXPECT_EQ(returned->GetName(), "Renamed");
    EXPECT_FALSE(returned->IsActiveSelf());
    EXPECT_EQ(returned->GetTransform().GetLocalPosition(), Math::Vector3(7, 8, 9));
    LevelObject* lid = levels.GetEditLevel()->FindObjectByName("Changed Lid");
    ASSERT_NE(lid, nullptr);
    EXPECT_EQ(lid->GetParent(), returned);
    ASSERT_EQ(lid->GetChildren().size(), 1u);
    EXPECT_EQ(lid->GetChildren()[0]->GetName(), "On Lid");
    ASSERT_NE(levels.GetEditLevel()->FindObject(added), nullptr);
    EXPECT_EQ(levels.GetEditLevel()->FindObject(added)->GetParent(), returned);
}

TEST_F(ProjectFixture, LeavingAnEditedVariantAsksFirst)
{
    Editor::LevelObjectEditService& editing = m_context.GetLevelObjectEditService();
    LevelObject* source = m_context.GetObjectEditService().CreateObject(LevelObject::StaticType(), "Source");
    Core::Guid variant = m_context.GetAssetCreationService().CreateVariantAsset(*source, "");
    std::filesystem::path file = Assets::AssetDatabase::Get().GetAbsolutePath(*Assets::AssetDatabase::Get().FindRecord(variant));
    ASSERT_TRUE(m_context.GetLevelService().IsDirty());
    Editor::UnsavedChangesDialog dialog;
    auto edit = [&](const char* name)
    {
        ASSERT_TRUE(editing.OpenLevelObjectEditor(variant));
        m_context.GetLevelService().GetEditLevel()->GetCollections()[0]->GetRoots()[0]->SetName(name);
        editing.MarkDirty();
    };
    auto request = [&]
    {
        dialog.Request([&] { editing.CloseLevelObjectEditor(Editor::EditorChanges::Discard); }, Editor::UnsavedChangesScope::EditedLevelObject);
        dialog.Update(m_context);
    };
    auto fileHas = [&](const char* name) { return Core::FileSystem::ReadText(file)->find(name) != std::string::npos; };

    ASSERT_TRUE(editing.OpenLevelObjectEditor(variant));
    request();
    EXPECT_FALSE(dialog.IsAsking());
    EXPECT_FALSE(editing.IsEditingLevelObject());

    edit("Dropped");
    request();
    ASSERT_TRUE(dialog.IsAsking());
    EXPECT_FALSE(fileHas("Dropped"));
    dialog.Choose(Editor::UnsavedChangesChoice::Cancel);
    dialog.Update(m_context);
    EXPECT_TRUE(editing.IsEditingLevelObject());
    EXPECT_TRUE(editing.IsDirty());
    request();
    dialog.Choose(Editor::UnsavedChangesChoice::Discard);
    dialog.Update(m_context);
    EXPECT_FALSE(editing.IsEditingLevelObject());
    EXPECT_FALSE(fileHas("Dropped"));

    edit("Saved");
    request();
    dialog.Choose(Editor::UnsavedChangesChoice::Save);
    dialog.Update(m_context);
    EXPECT_FALSE(editing.IsEditingLevelObject());
    EXPECT_TRUE(fileHas("Saved"));
    EXPECT_TRUE(m_context.GetLevelService().IsDirty());
}
