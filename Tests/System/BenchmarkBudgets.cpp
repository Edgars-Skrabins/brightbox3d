#include "System/BenchmarkBudgets.h"

#include "Common/TestUtilities.h"
#include "Runtime/ProfileReportSchema.h"

#include <format>

namespace DeimosForge::Tests
{
    namespace Schema = Runtime::ProfileReportSchema;
    using Serialization::JsonValue;

    namespace
    {
        void CheckValue(BudgetCheck& check, const JsonValue& benchmark, const char* name, const JsonValue* measured)
        {
            double budget = benchmark[name].GetDouble();
            bool isWithin = measured && measured->GetDouble() <= budget;
            check.details += measured ? std::format("{} {:.3f} of {:.3f}{}; ", name, measured->GetDouble(), budget, isWithin ? "" : " (over budget)") : std::format("{} was not measured; ", name);
            if (!isWithin)
            {
                check.result = BudgetResult::Exceeded;
            }
        }

        const JsonValue* FindMedian(const JsonValue& profile, const char* name)
        {
            const JsonValue* times = Serialization::FindMember(profile, name);
            return times ? &(*times)[Schema::Median] : nullptr;
        }
    }

    Serialization::JsonDocument LoadBudgets()
    {
        Serialization::JsonDocument budgets;
        EXPECT_TRUE(Succeeded(Serialization::LoadJsonFile(std::filesystem::path(DEIMOS_SAMPLES_DIR) / "Benchmarks" / "Budgets.json", budgets)));
        return budgets;
    }

    std::string BenchmarkLevelPath(const JsonValue& benchmark)
    {
        return std::string("Levels/") + benchmark[Schema::Level].GetString() + ".level";
    }

    BudgetCheck CheckProfile(const JsonValue& budgets, const JsonValue& profile)
    {
        BudgetCheck check;
        for (const JsonValue& benchmark : budgets["benchmarks"].GetArray())
        {
            if (profile[Schema::Level] == BenchmarkLevelPath(benchmark).c_str())
            {
                CheckValue(check, benchmark, "cpu", FindMedian(profile, Schema::Cpu));
                CheckValue(check, benchmark, "gpu", FindMedian(profile, Schema::Gpu));
                CheckValue(check, benchmark, "processMemory", Serialization::FindMember(profile[Schema::Memory], Schema::Process));
                CheckValue(check, benchmark, "gpuMemory", Serialization::FindMember(profile[Schema::Memory], Schema::Gpu));
            }
        }
        if (budgets[Schema::Machine] != profile[Schema::Machine] || budgets[Schema::BuildType] != profile[Schema::BuildType])
        {
            check.result = BudgetResult::OtherMachine;
        }
        return check;
    }
}
