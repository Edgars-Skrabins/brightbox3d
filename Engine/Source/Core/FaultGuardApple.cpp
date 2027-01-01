#include "Core/FaultGuardPlatform.h"

#include <execinfo.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/ucontext.h>

#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <array>
#include <cstdlib>
#include <exception>
#include <vector>

namespace BrightBox3D::Core::FaultGuardPlatform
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
            sigjmp_buf target;
            GuardFrame* previous = nullptr;
            FaultKind kind = FaultKind::Unknown;
            uintptr_t address = 0;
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
        std::array<struct sigaction, NSIG> s_previousActions{};
        std::terminate_handler s_previousTerminate = nullptr;

        void Trace(const char* where, int signal, uintptr_t address, const ucontext_t* context)
        {
            stack_t kernel{};
            int result = sigaltstack(nullptr, &kernel);
            sigset_t mask;
            pthread_sigmask(SIG_SETMASK, nullptr, &mask);
            uint64_t thread = 0;
            pthread_threadid_np(nullptr, &thread);
            uintptr_t here = reinterpret_cast<uintptr_t>(__builtin_frame_address(0));
            uintptr_t low = reinterpret_cast<uintptr_t>(kernel.ss_sp);
            char line[512];
            int length = snprintf(line, sizeof(line), "TRACE %s thread=%llu signal=%d address=%lx here=%lx onAlt=%d alt=%lx+%lx flags=%x result=%d mask=%x stack=%lx-%lx ucOnstack=%d ucMask=%x ucSp=%lx\n",
                where, thread, signal, address, here, here >= low && here < low + kernel.ss_size, low, kernel.ss_size, kernel.ss_flags, result, mask, s_stack.low, s_stack.high,
                context ? context->uc_onstack : -1, context ? context->uc_sigmask : 0,
#if defined(__aarch64__)
                context ? static_cast<uintptr_t>(__darwin_arm_thread_state64_get_sp(context->uc_mcontext->__ss)) : 0);
#else
                static_cast<uintptr_t>(0));
#endif
            write(STDERR_FILENO, line, static_cast<size_t>(length));
        }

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
            Trace("return", 0, 0, nullptr);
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
            Trace("handler", signal, reinterpret_cast<uintptr_t>(info->si_addr), static_cast<ucontext_t*>(context));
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
            Trace("enter", 0, 0, nullptr);
            step(context);
            return StepResult::Completed;
        }
        Trace("faulted", 0, 0, nullptr);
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
}

extern "C" [[noreturn]] void __cxa_pure_virtual()
{
    BrightBox3D::Core::FaultGuard::Raise(BrightBox3D::Core::FaultKind::PureVirtualCall);
    std::abort();
}
