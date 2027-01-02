#include "Common/TestUtilities.h"
#include "Core/FileSystem.h"
#include "Core/Process.h"
#include "Runtime/BuildLayout.h"
#include "Runtime/ProfileReportSchema.h"
#include "System/BenchmarkBudgets.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iostream>
#include <string>
#include <vector>

using namespace DeimosForge;
using Serialization::JsonDocument;
using Tests::BudgetCheck;
using Tests::BudgetResult;
namespace Schema = Runtime::ProfileReportSchema;

namespace
{
    constexpr int Runs = 3;
    constexpr const char* Frames = "360";

    constexpr const char* Budgets = R"json({
        "machine": { "device": "Metal (Test)", "cores": 8 },
        "buildType": "Release",
        "benchmarks": [{ "level": "Boxes", "cpu": 2.0, "gpu": 3.0, "processMemory": 1000, "gpuMemory": 500 }]
    })json";

    std::string MakeProfile(const std::string& device, double cpu)
    {
        return std::format(R"json({{
            "machine": {{ "device": "{}", "cores": 8 }},
            "buildType": "Release",
            "level": "Levels/Boxes.level",
            "cpu": {{ "median": {} }},
            "gpu": {{ "median": 3.0 }},
            "memory": {{ "process": 900, "gpu": 500 }}
        }})json", device, cpu);
    }

    BudgetCheck Check(const std::string& profileText)
    {
        JsonDocument budgets;
        JsonDocument profile;
        EXPECT_TRUE(Tests::Succeeded(Serialization::ParseJson(Budgets, budgets)));
        EXPECT_TRUE(Tests::Succeeded(Serialization::ParseJson(profileText, profile)));
        return Tests::CheckProfile(budgets, profile);
    }

    class BenchmarkTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            if (!std::getenv("DEIMOS_RUN_BENCHMARKS"))
            {
                GTEST_SKIP() << "Set DEIMOS_RUN_BENCHMARKS=1 to run the benchmarks";
            }
            std::filesystem::path samples = DEIMOS_SAMPLES_DIR;
            std::filesystem::copy(samples / "Benchmarks", m_root, std::filesystem::copy_options::recursive);
            ASSERT_NO_FATAL_FAILURE(Run("DeimosEditor", { m_root.string(), "--compile" }));
        }

        void Run(const std::string& program, std::vector<std::string> arguments) const
        {
            arguments.insert(arguments.begin(), (Core::FileSystem::ExecutableDirectory() / program).string());
            Core::ProcessResult run = Core::Process::Run(arguments, m_root, nullptr, Core::ProcessConsole::Default, Tests::CleanEnvironment(m_root / "Home"));
            ASSERT_EQ(run.exitCode, 0) << run.output;
        }

        JsonDocument ProfileLevel(const std::string& level) const
        {
            std::filesystem::path path = m_root / "profile.json";
            Run(Runtime::BuildLayout::PlayerExecutableFileName(), { "--project", m_root.string(), "--level", level, "--frames", Frames, "--profile", path.string() });
            JsonDocument profile;
            EXPECT_TRUE(Tests::Succeeded(Serialization::LoadJsonFile(path, profile)));
            return profile;
        }

        JsonDocument ProfileMiddleRun(const std::string& level) const
        {
            std::vector<JsonDocument> profiles;
            for (int run = 0; run < Runs; ++run)
            {
                profiles.push_back(ProfileLevel(level));
                if (HasFatalFailure())
                {
                    return {};
                }
            }
            std::ranges::sort(profiles, {}, [](const JsonDocument& profile) { return profile[Schema::Cpu][Schema::Median].GetDouble(); });
            return std::move(profiles[Runs / 2]);
        }

        std::filesystem::path m_root = Tests::MakeTempDirectory("Benchmarks");
    };
}

TEST(BenchmarkBudgetTests, OnlyValuesOverTheirBudgetFail)
{
    EXPECT_EQ(Check(MakeProfile("Metal (Test)", 2.0)).result, BudgetResult::Within);
    BudgetCheck over = Check(MakeProfile("Metal (Test)", 2.1));
    EXPECT_EQ(over.result, BudgetResult::Exceeded);
    EXPECT_NE(over.details.find("cpu 2.100 of 2.000 (over budget)"), std::string::npos) << over.details;
    EXPECT_NE(over.details.find("gpu 3.000 of 3.000;"), std::string::npos) << over.details;
}

TEST(BenchmarkBudgetTests, AnotherMachineIsNotCompared)
{
    BudgetCheck other = Check(MakeProfile("Metal (Other)", 9.0));
    EXPECT_EQ(other.result, BudgetResult::OtherMachine);
    EXPECT_NE(other.details.find("cpu 9.000"), std::string::npos) << other.details;
}

TEST_F(BenchmarkTests, EveryLevelStaysWithinItsBudget)
{
    JsonDocument budgets = Tests::LoadBudgets();
    bool isCompared = true;
    for (const Serialization::JsonValue& benchmark : budgets["benchmarks"].GetArray())
    {
        std::string name = benchmark[Schema::Level].GetString();
        JsonDocument profile = ProfileMiddleRun(Tests::BenchmarkLevelPath(benchmark));
        ASSERT_FALSE(HasFatalFailure());
        Serialization::SaveJsonFile(Tests::TestOutputPath("Benchmark_" + name + ".json"), profile);
        BudgetCheck check = Tests::CheckProfile(budgets, profile);
        std::cout << name << ": " << check.details << "\n";
        EXPECT_NE(check.result, BudgetResult::Exceeded) << name << ": " << check.details;
        isCompared &= check.result != BudgetResult::OtherMachine;
    }
    if (!isCompared)
    {
        GTEST_SKIP() << "The budgets were set on another machine or build type, so the numbers above were not compared";
    }
}
