#include "Common/TestUtilities.h"
#include "Core/EngineFingerprint.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Runtime/EngineStamp.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace DeimosForge;

namespace
{
    constexpr const char* Marker = "FINGERPRINT_MISMATCH";

    class EngineFingerprintTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_engine = CreateEngine("First Engine");
        }

        static void Write(const std::filesystem::path& path, const std::string& text)
        {
            ASSERT_TRUE(Core::FileSystem::WriteText(path, text));
        }

        static void WriteSdk(const std::filesystem::path& engine, const std::string& buildType)
        {
            std::string root = engine.generic_string();
            Write(engine / "Sdk.cmake", "set(DEIMOS_ENGINE_SOURCE_DIR \"" + root + "\")\nset(DEIMOS_ENGINE_GENERATED_INCLUDE \"" + root + "/Generated\")\nset(DEIMOS_RAPIDJSON_INCLUDE \"" + root + "/RapidJson\")\nset(DEIMOS_ENGINE_BUILD_TYPE \"" + buildType + "\")\n");
        }

        static std::filesystem::path CreateEngine(const std::string& name)
        {
            std::filesystem::path engine = Tests::MakeTempDirectory("Fingerprint") / name;
            Write(engine / "Engine/Source/Core/Object.h", "struct Object {};");
            Write(engine / "Engine/Source/Core/Object.cpp", "#include \"Object.h\"");
            Write(engine / "Packages/Physics/Source/Physics/Collider.h", "class Collider {};");
            Write(engine / "Generated/Icon.h", "enum class Icon {};");
            Write(engine / "RapidJson/rapidjson/document.h", "class Document;");
            Write(engine / "cmake/DeimosGame.cmake", "set(GAME 1)");
            Write(engine / "cmake/DeimosReflection.cmake", "set(REFLECTION 1)");
            WriteSdk(engine, "RelWithDebInfo");
            return engine;
        }

        static Core::ProcessResult RunScript(const std::filesystem::path& engine, std::vector<std::string> options)
        {
            std::vector<std::string> command = { DEIMOS_CMAKE_COMMAND, "-DDEIMOS_SDK=" + (engine / "Sdk.cmake").generic_string() };
            command.insert(command.end(), options.begin(), options.end());
            command.insert(command.end(), { "-P", DEIMOS_REPOSITORY_DIR "/cmake/EngineFingerprint.cmake" });
            return Core::Process::Run(command, engine);
        }

        static std::filesystem::path GetHeaderList(const std::filesystem::path& engine)
        {
            return engine / "Output" / "Headers.txt";
        }

        static std::string Compute(const std::filesystem::path& engine)
        {
            std::filesystem::path text = engine / "Output" / "Fingerprint.txt";
            std::filesystem::path source = engine / "Output" / "Fingerprint.cpp";
            Core::ProcessResult result = RunScript(engine, { "-DOUTPUT_TEXT=" + text.generic_string(), "-DOUTPUT_SOURCE=" + source.generic_string(), "-DOUTPUT_HEADERS=" + GetHeaderList(engine).generic_string() });
            EXPECT_EQ(result.exitCode, 0) << result.output;
            std::string fingerprint = Core::FileSystem::ReadText(text).value_or("");
            EXPECT_EQ(fingerprint.size(), 64u);
            EXPECT_NE(Core::FileSystem::ReadText(source).value_or("").find("\"" + fingerprint + "\""), std::string::npos);
            return fingerprint;
        }

        static Core::ProcessResult Check(const std::filesystem::path& engine, const std::string& expected)
        {
            return RunScript(engine, { "-DEXPECTED=" + expected, std::string("-DMISMATCH_MARKER=") + Marker });
        }

        std::filesystem::path m_engine;
    };
}

TEST_F(EngineFingerprintTests, DependsOnContentsAndNotOnTheFolderOrDates)
{
    std::string fingerprint = Compute(m_engine);
    EXPECT_EQ(Compute(CreateEngine("Second Engine")), fingerprint);

    std::filesystem::path header = m_engine / "Engine/Source/Core/Object.h";
    std::filesystem::last_write_time(header, std::filesystem::last_write_time(header) + std::chrono::hours(1));
    Write(m_engine / "Engine/Source/Core/Object.cpp", "changed");
    EXPECT_EQ(Compute(m_engine), fingerprint);
}

TEST_F(EngineFingerprintTests, ChangesWithEverythingScriptsCompileAgainst)
{
    std::string previous = Compute(m_engine);
    auto expectChange = [&](const char* change)
    {
        std::string current = Compute(m_engine);
        EXPECT_NE(current, previous) << change;
        previous = current;
    };

    for (const char* file : { "Engine/Source/Core/Object.h", "Packages/Physics/Source/Physics/Collider.h", "Generated/Icon.h", "RapidJson/rapidjson/document.h", "cmake/DeimosGame.cmake", "cmake/DeimosReflection.cmake" })
    {
        Write(m_engine / file, "changed");
        expectChange(file);
    }
    Write(m_engine / "Engine/Source/Core/Added.h", "");
    expectChange("added header");
    std::filesystem::rename(m_engine / "Engine/Source/Core/Added.h", m_engine / "Engine/Source/Core/Renamed.h");
    expectChange("renamed header");
    std::filesystem::remove(m_engine / "Engine/Source/Core/Renamed.h");
    expectChange("removed header");
    WriteSdk(m_engine, "Debug");
    expectChange("build type");
}

TEST_F(EngineFingerprintTests, CheckReportsAMismatch)
{
    std::string fingerprint = Compute(m_engine);
    Core::ProcessResult matching = Check(m_engine, fingerprint);
    EXPECT_EQ(matching.exitCode, 0) << matching.output;
    EXPECT_EQ(matching.output.find(Marker), std::string::npos);

    Write(m_engine / "Engine/Source/Core/Object.h", "changed");
    Core::ProcessResult changed = Check(m_engine, fingerprint);
    EXPECT_NE(changed.exitCode, 0);
    EXPECT_NE(changed.output.find(Marker), std::string::npos) << changed.output;
}

TEST_F(EngineFingerprintTests, AHeaderListLimitsTheCheckToItsHeaders)
{
    std::string fingerprint = Compute(m_engine);
    std::filesystem::path installed = m_engine.parent_path() / "Engine [dev]";
    std::filesystem::copy(m_engine, installed, std::filesystem::copy_options::recursive);
    WriteSdk(installed, "RelWithDebInfo");
    std::string sdk = Core::FileSystem::ReadText(installed / "Sdk.cmake").value_or("");
    Write(installed / "Sdk.cmake", sdk + "set(DEIMOS_ENGINE_HEADER_LIST \"" + GetHeaderList(installed).generic_string() + "\")\n");
    Write(installed / "Engine/Source/Core/Leftover.h", "");
    Core::ProcessResult matching = Check(installed, fingerprint);
    EXPECT_EQ(matching.exitCode, 0) << matching.output;

    std::filesystem::path header = installed / "Engine/Source/Core/Object.h";
    std::string original = Core::FileSystem::ReadText(header).value_or("");
    Write(header, "changed");
    EXPECT_NE(Check(installed, fingerprint).output.find(Marker), std::string::npos);
    Write(header, original);
    EXPECT_EQ(Check(installed, fingerprint).exitCode, 0);
    std::filesystem::remove(header);
    EXPECT_NE(Check(installed, fingerprint).output.find(Marker), std::string::npos);
}

TEST_F(EngineFingerprintTests, TheEngineOnDiskMatchesTheRunningEngine)
{
    std::optional<std::string> onDisk = Core::FileSystem::ReadText(Core::FileSystem::ExecutableDirectory() / Runtime::EngineStamp::FileName);
    ASSERT_TRUE(onDisk);
    EXPECT_EQ(*onDisk, Core::EngineFingerprint());
}
