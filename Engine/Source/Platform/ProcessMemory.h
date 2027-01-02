#pragma once

#include <cstdint>
#include <optional>

namespace DeimosForge::Platform
{
    struct ProcessMemoryUsage
    {
        uint64_t current = 0;
        uint64_t peak = 0;
    };

    std::optional<ProcessMemoryUsage> ProcessMemory();
}
