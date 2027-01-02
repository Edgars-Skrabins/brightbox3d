#pragma once

#include "Core/FaultGuard.h"

namespace DeimosForge::Core::FaultGuardPlatform
{
    using Step = void (*)(void*);

    enum class StepResult
    {
        Completed,
        Faulted
    };

    void PrepareThread();
    StepResult Invoke(Step step, void* context, Fault& fault);
    void Raise(FaultKind kind);
    std::vector<void*> CurrentExceptionFrames();
}
