#include "Platform/ProcessMemory.h"

#include <windows.h>
#include <psapi.h>

namespace DeimosForge::Platform
{
    std::optional<ProcessMemoryUsage> ProcessMemory()
    {
        PROCESS_MEMORY_COUNTERS_EX counters{};
        if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters)))
        {
            return std::nullopt;
        }
        return ProcessMemoryUsage{ .current = counters.PrivateUsage, .peak = counters.PeakPagefileUsage };
    }
}
