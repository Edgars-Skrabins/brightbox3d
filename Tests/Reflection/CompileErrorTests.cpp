#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace DeimosForge;

namespace
{
    std::filesystem::path SnippetPath(const std::string& name)
    {
        return std::filesystem::path(DEIMOS_COMPILE_ERROR_SNIPPETS) / (name + ".snippet");
    }

    Core::ProcessResult CompileSnippet(const std::string& name)
    {
        std::vector<std::string> arguments = { DEIMOS_CXX_COMPILER };
#if defined(_MSC_VER)
        arguments.insert(arguments.end(), { "/nologo", "/std:c++20", "/Zs", "/TP", "/I" DEIMOS_ENGINE_SOURCE_DIR, "/I" DEIMOS_ENGINE_GENERATED_DIR });
#else
        arguments.insert(arguments.end(), { "-std=c++20", "-fsyntax-only", "-x", "c++", "-Werror=reorder-init-list", "-I" DEIMOS_ENGINE_SOURCE_DIR, "-I" DEIMOS_ENGINE_GENERATED_DIR });
        if (std::string(DEIMOS_OSX_SYSROOT).size() > 0)
        {
            arguments.insert(arguments.end(), { "-isysroot", DEIMOS_OSX_SYSROOT });
        }
#endif
        arguments.push_back(SnippetPath(name).string());
        return Core::Process::Run(arguments);
    }

    int LineOf(const std::string& name, const std::string& text)
    {
        std::string source = Core::FileSystem::ReadText(SnippetPath(name)).value_or("");
        size_t position = source.find(text);
        return position == std::string::npos ? -1 : 1 + static_cast<int>(std::count(source.begin(), source.begin() + static_cast<std::ptrdiff_t>(position), '\n'));
    }

    void ExpectErrorAtMacro(const std::string& name)
    {
        Core::ProcessResult result = CompileSnippet(name);
        ASSERT_TRUE(result.started);
        EXPECT_NE(result.exitCode, 0) << name << " compiled but should not";
        std::string line = std::to_string(LineOf(name, "DeimosProperty("));
#if defined(_MSC_VER)
        std::string location = name + ".snippet(" + line + ")";
#else
        std::string location = name + ".snippet:" + line;
#endif
        EXPECT_NE(result.output.find(location), std::string::npos) << result.output;
    }
}

TEST(CompileErrorTests, ValidMetadataCompiles)
{
    Core::ProcessResult result = CompileSnippet("Valid");
    ASSERT_TRUE(result.started);
    EXPECT_EQ(result.exitCode, 0) << result.output;
}

TEST(CompileErrorTests, UnknownFieldIsAnError)
{
    ExpectErrorAtMacro("UnknownField");
}

TEST(CompileErrorTests, MisspelledEnumValueIsAnError)
{
    ExpectErrorAtMacro("MisspelledEnumValue");
}

TEST(CompileErrorTests, OutOfOrderFieldsAreAnError)
{
    ExpectErrorAtMacro("OutOfOrderFields");
}

TEST(CompileErrorTests, StringCategoryIsAnError)
{
    ExpectErrorAtMacro("StringCategory");
}

TEST(CompileErrorTests, HeaderToolRejectsOldStyleSpecifiers)
{
    std::filesystem::path output = Tests::MakeTempDirectory("CompileErrors") / "OldStyleSpecifier.gen.cpp";
    Core::ProcessResult result = Core::Process::Run({ DEIMOS_HEADER_TOOL, "--header", SnippetPath("OldStyleSpecifier").string(), "--include", "OldStyleSpecifier.h", "--output", output.string() });
    ASSERT_TRUE(result.started);
    EXPECT_NE(result.exitCode, 0);
    std::string location = "OldStyleSpecifier.snippet:" + std::to_string(LineOf("OldStyleSpecifier", "DeimosProperty(")) + ": error: Old-style DeimosProperty argument 'EditAnywhere'";
    EXPECT_NE(result.output.find(location), std::string::npos) << result.output;
}

TEST(HeaderToolTests, ContinuedMacrosAreSkippedWithAnyLineEnding)
{
    std::filesystem::path folder = Tests::MakeTempDirectory("HeaderTool");
    for (const std::string& lineEnding : { std::string("\n"), std::string("\r\n") })
    {
        std::string source;
        for (const char* line : { "#define OPEN_SCOPE() \\", "    namespace Unfinished \\", "    {", "DeimosClass()", "class Thing : public Base", "{", "    DeimosBody()", "};" })
        {
            source += line + lineEnding;
        }
        std::filesystem::path header = folder / "Thing.h";
        std::filesystem::path output = folder / "Thing.gen.cpp";
        ASSERT_TRUE(Core::FileSystem::WriteText(header, source));
        Core::ProcessResult result = Core::Process::Run({ DEIMOS_HEADER_TOOL, "--header", header.string(), "--include", "Thing.h", "--output", output.string() });
        ASSERT_TRUE(result.started);
        ASSERT_EQ(result.exitCode, 0) << result.output;
        std::string generated = Core::FileSystem::ReadText(output).value_or("");
        EXPECT_NE(generated.find("::Thing::StaticType"), std::string::npos) << generated;
        EXPECT_EQ(generated.find("Unfinished"), std::string::npos) << generated;
    }
}
