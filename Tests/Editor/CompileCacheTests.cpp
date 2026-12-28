#include "Common/TestUtilities.h"
#include "CompileCache.h"
#include "Core/FileSystem.h"
#include "Runtime/EngineStamp.h"

#include <gtest/gtest.h>

using namespace BrightBox3D;

namespace
{
    class CompileCacheTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_root = Tests::MakeTempDirectory("CompileCache");
            m_build = m_root / "Project" / "Cache" / "Build";
            m_toolchain.cmake = AddFile("Engine/cmake.exe");
            m_toolchain.ninja = AddFile("Engine/ninja.exe");
            m_toolchain.compiler = AddFile("Compiler/cl.exe");
            m_sdk = AddFile("Engine/Sdk.cmake");
            ASSERT_TRUE(Runtime::EngineStamp::Write(m_build));
            WriteCache("Ninja");
        }

        void TearDown() override
        {
            std::filesystem::remove_all(m_root);
        }

        std::filesystem::path AddFile(const std::string& name) const
        {
            EXPECT_TRUE(Core::FileSystem::WriteText(m_root / name, name));
            return m_root / name;
        }

        void WriteCache(const std::string& generator) const
        {
            std::string text = "# Comment\r\nCMAKE_HOME_DIRECTORY:INTERNAL=" + (m_root / "Project").generic_string()
                + "\r\nBRIGHT_SDK:FILEPATH=" + m_sdk.generic_string()
                + "\nCMAKE_COMMAND:INTERNAL=" + m_toolchain.cmake.generic_string()
                + "\nCMAKE_GENERATOR:INTERNAL=" + generator
                + "\nCMAKE_MAKE_PROGRAM:FILEPATH=" + m_toolchain.ninja.generic_string()
                + "\nCMAKE_CXX_COMPILER:STRING=" + m_toolchain.compiler.generic_string() + "\n";
            ASSERT_TRUE(Core::FileSystem::WriteText(m_build / "CMakeCache.txt", text));
        }

        bool IsCurrent() const
        {
            return Editor::CompileCache::IsCurrent(m_build, { m_root / "Project", m_sdk, m_toolchain });
        }

        std::filesystem::path m_root;
        std::filesystem::path m_build;
        std::filesystem::path m_sdk;
        Editor::Toolchain m_toolchain;
    };
}

TEST_F(CompileCacheTests, MatchingInputsAreCurrent)
{
    EXPECT_TRUE(IsCurrent());
}

TEST_F(CompileCacheTests, AnotherEngineVersionIsNotCurrent)
{
    ASSERT_TRUE(Core::FileSystem::WriteText(m_build / Runtime::EngineStamp::FileName, "0.0.1"));
    EXPECT_FALSE(IsCurrent());
    std::filesystem::remove(m_build / Runtime::EngineStamp::FileName);
    EXPECT_FALSE(IsCurrent());
}

TEST_F(CompileCacheTests, MovedOrReplacedToolsAreNotCurrent)
{
    m_sdk = AddFile("Moved/Sdk.cmake");
    EXPECT_FALSE(IsCurrent());
    WriteCache("Ninja");
    EXPECT_TRUE(IsCurrent());
    m_toolchain.compiler = AddFile("Compiler/New/cl.exe");
    EXPECT_FALSE(IsCurrent());
    WriteCache("Ninja");
    EXPECT_TRUE(IsCurrent());
    m_toolchain.cmake = AddFile("Moved/cmake.exe");
    EXPECT_FALSE(IsCurrent());
}

TEST_F(CompileCacheTests, AnUninstalledCompilerIsNotCurrent)
{
    std::filesystem::path compiler = m_toolchain.compiler;
    m_toolchain.compiler.clear();
    EXPECT_TRUE(IsCurrent());
    std::filesystem::remove(compiler);
    EXPECT_FALSE(IsCurrent());
}

TEST_F(CompileCacheTests, AnotherGeneratorOrMissingCacheIsNotCurrent)
{
    WriteCache("Unix Makefiles");
    EXPECT_FALSE(IsCurrent());
    std::filesystem::remove(m_build / "CMakeCache.txt");
    EXPECT_FALSE(IsCurrent());
}
