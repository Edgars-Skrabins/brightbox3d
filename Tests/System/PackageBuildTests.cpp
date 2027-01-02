#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Core/SharedLibrary.h"
#include "Core/Version.h"
#include "EditorContext.h"
#include "HotReload.h"
#include "Reflection/TypeRegistry.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/EnginePackages.h"
#include "Scripts/ScriptFiles.h"
#include "System/SampleProjectTests.h"

#include <gtest/gtest.h>

#include <format>
#include <set>

using namespace DeimosForge;

namespace
{
    constexpr const char* ProjectName = "PackageGame";
    constexpr const char* PhysicsScript = R"(#include "Physics/Rigidbody.h"
const DeimosForge::Reflection::TypeInfo& Body = DeimosForge::Physics::Rigidbody::StaticType();
)";

    class PackageBuildTests : public ::testing::Test
    {
    protected:
        void CreateProject(Runtime::ProjectKind kind = Runtime::ProjectKind::Game3D) const
        {
            ASSERT_TRUE(Tests::Succeeded(Runtime::Project::Create(m_project, ProjectName, kind)));
            ASSERT_TRUE(Tests::Succeeded(Editor::ScriptFiles::CreateScript(m_project / "Scripts", "", "Spinner", Editor::ScriptTemplate::Component)));
        }

        void SetPackages(std::vector<Runtime::ProjectPackage> packages) const
        {
            ASSERT_TRUE(Tests::Succeeded(Runtime::ProjectPackages(std::move(packages)).Save(m_project)));
        }

        Core::ProcessResult RunProgram(const std::filesystem::path& program, std::vector<std::string> arguments) const
        {
            arguments.insert(arguments.begin(), program.string());
            return Core::Process::Run(arguments, m_root, nullptr, Core::ProcessConsole::Default, Tests::CleanEnvironment(m_root / "Home"));
        }

        Core::ProcessResult RunEditor(const std::string& action) const
        {
            return RunProgram(Core::FileSystem::ExecutableDirectory() / "DeimosEditor", { m_project.string(), action });
        }

        void ExpectGameRunsWithOnly(const std::set<std::string>& libraries) const
        {
            Core::ProcessResult built = RunEditor("--build");
            ASSERT_EQ(built.exitCode, 0) << built.output;
            for (const Runtime::EnginePackages::Module& module : Runtime::EnginePackages::GetModules())
            {
                EXPECT_EQ(std::filesystem::exists(m_output / Core::SharedLibrary::PlatformFileName(module.library)), libraries.contains(module.library)) << module.library;
            }
            Core::ProcessResult packaged = RunProgram(m_output / ProjectName, { "--frames", "5" });
            EXPECT_EQ(packaged.exitCode, 0) << packaged.output;
            Core::ProcessResult played = RunProgram(Core::FileSystem::ExecutableDirectory() / Runtime::BuildLayout::PlayerExecutableFileName(), { "--project", m_project.string(), "--frames", "5" });
            EXPECT_EQ(played.exitCode, 0) << played.output;
        }

        std::filesystem::path m_root = Tests::MakeTempDirectory("Package Builds");
        std::filesystem::path m_project = m_root / ProjectName;
        std::filesystem::path m_output = m_project / "Build" / Runtime::BuildLayout::PlatformFolderName();
    };

    void WriteComponent(const std::filesystem::path& folder, const std::string& name)
    {
        ASSERT_TRUE(Core::FileSystem::WriteText(folder / "Part.h", "#pragma once\n#include \"Level/LevelObjectComponent.h\"\n\nDeimosClass()\nclass " + name + " : public DeimosForge::Level::LevelObjectComponent\n{\n    DeimosBody()\n};\n"));
        ASSERT_TRUE(Core::FileSystem::WriteText(folder / "Part.cpp", "#include \"Part.h\"\n"));
    }
}

TEST_F(PackageBuildTests, AGameWithoutPackagesShipsNone)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject());
    ASSERT_NO_FATAL_FAILURE(ExpectGameRunsWithOnly({}));
    EXPECT_FALSE(std::filesystem::exists(m_output / "PackageContent"));
}

TEST_F(PackageBuildTests, AGameWithSpritesShipsOnlySprites)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject(Runtime::ProjectKind::Game2D));
    ASSERT_NO_FATAL_FAILURE(ExpectGameRunsWithOnly({ "DeimosSprites" }));
    EXPECT_TRUE(std::filesystem::exists(m_output / "PackageContent" / "Sprites"));
    EXPECT_FALSE(std::filesystem::exists(m_output / "PackageContent" / "UI"));
}

TEST_F(PackageBuildTests, ScriptsCompileOnlyWithThePackagesTheyUse)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject());
    ASSERT_TRUE(Core::FileSystem::WriteText(m_project / "Scripts" / "Body.cpp", PhysicsScript));
    Core::ProcessResult without = RunEditor("--compile");
    EXPECT_EQ(without.exitCode, 1) << without.output;
    EXPECT_NE(without.output.find("Physics/Rigidbody.h"), std::string::npos) << without.output;

    ASSERT_NO_FATAL_FAILURE(SetPackages({ { .name = "Physics" } }));
    ASSERT_NO_FATAL_FAILURE(ExpectGameRunsWithOnly({ "DeimosPhysics" }));
}

TEST_F(PackageBuildTests, AFolderPackageIsCompiledIntoTheGame)
{
    ASSERT_NO_FATAL_FAILURE(CreateProject());
    std::filesystem::path package = m_root / "Shared" / "Dialogue";
    ASSERT_NO_FATAL_FAILURE(WriteComponent(package / "Source", "DialogueSpeaker"));
    ASSERT_NO_FATAL_FAILURE(WriteComponent(package / "Features" / "Voices" / "Source", "DialogueVoice"));
    ASSERT_TRUE(Core::FileSystem::WriteText(package / "Package.json", "{ \"name\": \"Dialogue\", \"version\": \"1.0.0\", \"engine\": \"" + std::format("{}.{}", Core::Version::Engine().major, Core::Version::Engine().minor) + "\", \"features\": [ { \"name\": \"Voices\" } ] }"));

    Runtime::ProjectPackage dialogue{ .name = "Dialogue", .source = Runtime::PackageSource::Folder, .path = "../Shared/Dialogue", .version = "1.0.0" };
    for (bool hasVoices : { false, true })
    {
        dialogue.features = hasVoices ? std::vector<std::string>{ "Voices" } : std::vector<std::string>{};
        ASSERT_NO_FATAL_FAILURE(SetPackages({ dialogue }));
        Editor::EditorContext context;
        ASSERT_TRUE(Tests::Succeeded(context.GetProjectService().OpenProject(m_project)));
        Editor::HotReload reload(context);
        ASSERT_TRUE(Tests::Compile(reload)) << reload.GetStatusText();
        EXPECT_NE(Reflection::TypeRegistry::Find("DialogueSpeaker"), nullptr);
        EXPECT_EQ(Reflection::TypeRegistry::Find("DialogueVoice") != nullptr, hasVoices);
        reload.OnProjectClosed();
        context.GetProjectService().CloseProject();
    }
}
