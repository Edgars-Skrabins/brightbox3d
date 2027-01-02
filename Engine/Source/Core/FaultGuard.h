#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace DeimosForge::Core
{
    enum class FaultKind
    {
        MemoryAccess,
        StackOverflow,
        Arithmetic,
        IllegalInstruction,
        Assertion,
        PureVirtualCall,
        InvalidParameter,
        Terminate,
        Abort,
        Exception,
        Unknown,
        Count
    };

    struct Fault
    {
        FaultKind kind = FaultKind::Unknown;
        uintptr_t address = 0;
        std::string detail;
        std::vector<void*> frames;
    };

    class FaultGuard
    {
    public:
        template <typename Function>
        static std::optional<Fault> Run(Function&& function)
        {
            using Target = std::remove_reference_t<Function>;
            return RunStep([](void* context) { (*static_cast<Target*>(context))(); }, const_cast<void*>(static_cast<const void*>(std::addressof(function))));
        }

        static bool IsActive();
        static void Raise(FaultKind kind);
        static std::vector<void*> CurrentExceptionFrames();

    private:
        using Step = void (*)(void*);

        static std::optional<Fault> RunStep(Step step, void* context);
    };

    std::string DescribeFault(const Fault& fault);
}
