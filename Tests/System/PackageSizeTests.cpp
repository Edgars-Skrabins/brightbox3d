#include "Common/TestUtilities.h"
#include "Core/SharedLibrary.h"
#include "EditorContext.h"
#include "GameBuilder.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/ProjectPackages.h"
#include "System/BenchmarkBudgets.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <string>

using namespace DeimosForge;
using Serialization::JsonValue;

namespace
{
    uintmax_t SizeOf(const std::filesystem::path& path)
    {
        if (!std::filesystem::is_directory(path))
        {
            return std::filesystem::exists(path) ? std::filesystem::file_size(path) : 0;
        }
        uintmax_t size = 0;
        for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(path))
        {
            size += entry.is_regular_file() ? entry.file_size() : 0;
        }
        return size;
    }

    class PackageSizeTests : public ::testing::Test
    {
    protected:
        std::filesystem::path BuildGame(const std::string& name, const Runtime::ProjectPackages& packages) const
        {
            std::filesystem::path root = m_root / name;
            EXPECT_TRUE(Tests::Succeeded(Runtime::Project::Create(root, name)));
            EXPECT_TRUE(Tests::Succeeded(packages.Save(root)));
            Editor::EditorContext context;
            EXPECT_TRUE(Tests::Succeeded(context.GetProjectService().OpenProject(root)));
            std::filesystem::path output = Editor::GameBuilder::DefaultOutput(context);
            EXPECT_TRUE(Tests::Succeeded(Editor::GameBuilder::Build(context, output)));
            context.GetProjectService().CloseProject();
            return output;
        }

        static void ExpectWithin(const JsonValue* budget, const std::string& name, uintmax_t size)
        {
            std::cout << name << ": " << size << " bytes\n";
            if (budget)
            {
                EXPECT_LE(size, budget->GetUint64()) << name;
            }
        }

        std::filesystem::path m_root = Tests::MakeTempDirectory("PackageSizes");
    };

    const JsonValue* FindSizes(const Serialization::JsonDocument& budgets)
    {
        auto sizes = budgets["packageSizes"].GetArray();
        const auto* found = std::find_if(sizes.begin(), sizes.end(), [](const JsonValue& entry) { return entry["platform"] == Runtime::BuildLayout::PlatformFolderName() && entry["buildType"] == DEIMOS_BUILD_CONFIGURATION; });
        return found == sizes.end() ? nullptr : found;
    }
}

TEST_F(PackageSizeTests, GamesAndPackagesStayWithinTheirBudget)
{
    Serialization::JsonDocument budgets = Tests::LoadBudgets();
    const JsonValue* sizes = FindSizes(budgets);
    ExpectWithin(sizes ? &(*sizes)["emptyGame"] : nullptr, "emptyGame", SizeOf(BuildGame("EmptyGame", {})));
    std::filesystem::path full = BuildGame("FullGame", Runtime::EnginePackages::AllPackages());
    ExpectWithin(sizes ? &(*sizes)["fullGame"] : nullptr, "fullGame", SizeOf(full));
    for (const Runtime::EnginePackages::Module& module : Runtime::EnginePackages::GetModules())
    {
        const std::string& name = module.feature.empty() ? module.package : module.feature;
        uintmax_t library = SizeOf(full / Core::SharedLibrary::PlatformFileName(module.library));
        EXPECT_GT(library, 0u) << name;
        const JsonValue* budget = sizes ? Serialization::FindMember((*sizes)["packages"], name.c_str()) : nullptr;
        EXPECT_TRUE(budget || !sizes) << name << " has no budget";
        ExpectWithin(budget, name, library + SizeOf(Runtime::BuildLayout::GetPackageContentDirectory(full, name)));
    }
    if (!sizes)
    {
        GTEST_SKIP() << "There are no size budgets for this platform and build type, so the sizes above were not compared";
    }
}
