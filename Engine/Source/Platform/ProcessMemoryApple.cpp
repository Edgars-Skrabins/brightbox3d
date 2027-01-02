#include "Platform/ProcessMemory.h"

#include <mach/mach.h>

namespace DeimosForge::Platform
{
    std::optional<ProcessMemoryUsage> ProcessMemory()
    {
        task_vm_info_data_t info{};
        mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
        if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS)
        {
            return std::nullopt;
        }
        return ProcessMemoryUsage{ .current = info.phys_footprint, .peak = static_cast<uint64_t>(info.ledger_phys_footprint_peak) };
    }
}
