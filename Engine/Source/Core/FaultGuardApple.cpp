#include "Core/FaultGuardPlatform.h"

#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/ucontext.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <exception>
#include <typeinfo>
#include <vector>

namespace DeimosForge::Core::FaultGuardPlatform
{
    namespace
    {
        constexpr int MaxFrames = 48;
        constexpr size_t SignalStackSize = 128 * 1024;
        constexpr uintptr_t StackGuardSize = 1024 * 1024;
        constexpr uintptr_t ResumeGap = 4096;
        constexpr uintptr_t StackAlignment = 16;
        constexpr std::array<int, 6> HandledSignals = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP, SIGABRT };

        struct GuardFrame
        {
            sigjmp_buf target{};
            GuardFrame* previous = nullptr;
            FaultKind kind = FaultKind::Unknown;
            uintptr_t address = 0;
            std::array<void*, MaxFrames> frames{};
            int frameCount = 0;
        };

        struct ThrownException
        {
            const void* object = nullptr;
            std::array<void*, MaxFrames> frames{};
            int frameCount = 0;
        };

        struct StackBounds
        {
            uintptr_t low = 0;
            uintptr_t high = 0;

            bool Overflowed(uintptr_t address) const { return address >= low - StackGuardSize && address < high; }
        };

        thread_local GuardFrame* s_current = nullptr;
        thread_local StackBounds s_stack;
        thread_local ThrownException s_thrown;
        std::array<struct sigaction, NSIG> s_previousActions{};
        std::terminate_handler s_previousTerminate = nullptr;

        StackBounds CurrentStack()
        {
            pthread_t thread = pthread_self();
            uintptr_t high = reinterpret_cast<uintptr_t>(pthread_get_stackaddr_np(thread));
            return { high - pthread_get_stacksize_np(thread), high };
        }

        FaultKind KindOf(int signal, uintptr_t address)
        {
            switch (signal)
            {
            case SIGSEGV:
            case SIGBUS:
                return s_stack.Overflowed(address) ? FaultKind::StackOverflow : FaultKind::MemoryAccess;
            case SIGFPE:
                return FaultKind::Arithmetic;
            case SIGILL:
            case SIGTRAP:
                return FaultKind::IllegalInstruction;
            case SIGABRT:
                return FaultKind::Abort;
            default:
                return FaultKind::Unknown;
            }
        }

        [[noreturn]] void Leave(FaultKind kind)
        {
            GuardFrame* frame = s_current;
            frame->kind = kind;
            frame->address = 0;
            frame->frameCount = backtrace(frame->frames.data(), MaxFrames);
            siglongjmp(frame->target, 1);
        }

        [[noreturn]] void ReturnToGuard()
        {
            siglongjmp(s_current->target, 1);
        }

        void CaptureFrames(GuardFrame& frame, uintptr_t instruction, uintptr_t framePointer)
        {
            frame.frames[0] = reinterpret_cast<void*>(instruction);
            frame.frameCount = 1 + std::max(backtrace_from_fp(reinterpret_cast<void*>(framePointer), frame.frames.data() + 1, MaxFrames - 1), 0);
        }

        void ResumeAtGuard(GuardFrame& frame, ucontext_t& context)
        {
            uintptr_t stack = (reinterpret_cast<uintptr_t>(&frame) - ResumeGap) & ~(StackAlignment - 1);
            auto& registers = context.uc_mcontext->__ss;
#if defined(__aarch64__)
            CaptureFrames(frame, __darwin_arm_thread_state64_get_pc(registers), __darwin_arm_thread_state64_get_fp(registers));
            __darwin_arm_thread_state64_set_pc_fptr(registers, &ReturnToGuard);
            __darwin_arm_thread_state64_set_sp(registers, stack);
#else
            CaptureFrames(frame, registers.__rip, registers.__rbp);
            registers.__rip = reinterpret_cast<uintptr_t>(&ReturnToGuard);
            registers.__rsp = stack - sizeof(void*);
#endif
        }

        void OnSignal(int signal, siginfo_t* info, void* context)
        {
            if (s_current)
            {
                s_current->address = reinterpret_cast<uintptr_t>(info->si_addr);
                s_current->kind = KindOf(signal, s_current->address);
                ResumeAtGuard(*s_current, *static_cast<ucontext_t*>(context));
                return;
            }
            sigaction(signal, &s_previousActions[static_cast<size_t>(signal)], nullptr);
            raise(signal);
        }

        void OnTerminate()
        {
            FaultGuard::Raise(FaultKind::Terminate);
            if (s_previousTerminate)
            {
                s_previousTerminate();
            }
            std::abort();
        }

        void InstallHandlers()
        {
            struct sigaction action{};
            action.sa_sigaction = OnSignal;
            action.sa_flags = SA_SIGINFO | SA_ONSTACK;
            sigemptyset(&action.sa_mask);
            for (int signal : HandledSignals)
            {
                sigaction(signal, &action, &s_previousActions[static_cast<size_t>(signal)]);
            }
        }

        class FrameScope
        {
        public:
            explicit FrameScope(GuardFrame& frame) : m_previous(s_current) { s_current = &frame; }
            ~FrameScope() { s_current = m_previous; }

            FrameScope(const FrameScope&) = delete;
            FrameScope& operator=(const FrameScope&) = delete;

        private:
            GuardFrame* m_previous;
        };
    }

    void PrepareThread()
    {
        thread_local std::vector<char> signalStack;
        if (!signalStack.empty())
        {
            return;
        }
        static const bool installed = []
        {
            InstallHandlers();
            s_previousTerminate = std::set_terminate(OnTerminate);
            return true;
        }();
        static_cast<void>(installed);
        s_stack = CurrentStack();
        signalStack.resize(SignalStackSize);
        stack_t stack{};
        stack.ss_sp = signalStack.data();
        stack.ss_size = signalStack.size();
        sigaltstack(&stack, nullptr);
    }

    StepResult Invoke(Step step, void* context, Fault& fault)
    {
        GuardFrame frame;
        FrameScope scope(frame);
        if (sigsetjmp(frame.target, 1) == 0)
        {
            step(context);
            return StepResult::Completed;
        }
        fault.kind = frame.kind;
        fault.address = frame.address;
        fault.frames.assign(frame.frames.begin(), frame.frames.begin() + frame.frameCount);
        return StepResult::Faulted;
    }

    void Raise(FaultKind kind)
    {
        if (s_current)
        {
            Leave(kind);
        }
    }

    void RecordThrow(const void* exception)
    {
        s_thrown.object = exception;
        s_thrown.frameCount = backtrace(s_thrown.frames.data(), MaxFrames);
    }

    std::vector<void*> CurrentExceptionFrames()
    {
        void* current = abi::__cxa_current_primary_exception();
        abi::__cxa_decrement_exception_refcount(current);
        if (!current || current != s_thrown.object)
        {
            return {};
        }
        return std::vector<void*>(s_thrown.frames.begin(), s_thrown.frames.begin() + s_thrown.frameCount);
    }
}

extern "C" void __cxa_throw(void* exception, std::type_info* type, void (*destructor)(void*))
{
    using ThrowFunction = void (*)(void*, std::type_info*, void (*)(void*));
    static const ThrowFunction throwException = reinterpret_cast<ThrowFunction>(dlsym(RTLD_NEXT, "__cxa_throw"));
    DeimosForge::Core::FaultGuardPlatform::RecordThrow(exception);
    throwException(exception, type, destructor);
    std::abort();
}

extern "C" void __cxa_pure_virtual()
{
    DeimosForge::Core::FaultGuard::Raise(DeimosForge::Core::FaultKind::PureVirtualCall);
    std::abort();
}
