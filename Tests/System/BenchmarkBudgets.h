#pragma once

#include "Serialization/Json.h"

#include <cstdint>
#include <string>
#include <vector>

namespace DeimosForge::Tests
{
    enum class BudgetResult
    {
        Within,
        Exceeded,
        OtherMachine
    };

    struct BudgetCheck
    {
        BudgetResult result = BudgetResult::Within;
        std::string details;
    };

    Serialization::JsonDocument LoadBudgets();
    std::string BenchmarkLevelPath(const Serialization::JsonValue& benchmark);
    BudgetCheck CheckProfile(const Serialization::JsonValue& budgets, const Serialization::JsonValue& profile);
}
