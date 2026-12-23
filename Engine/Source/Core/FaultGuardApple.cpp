#include "Core/FaultGuardPlatform.h"

#include <execinfo.h>
#include <setjmp.h>
#include <signal.h>

#include <array>
#include <vector>

namespace BrightBox3D::Core::FaultGuardPlatform
{
    namespace
    {
        constexpr int MaxFrames = 48;
        constexpr size_t SignalStackSize = 128 * 1024;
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

        thread_local GuardFrame* s_current = nullptr;
        std::array<struct sigaction, NSIG> s_previousActions{};

        FaultKind KindOf(int signal)
        {
            switch (signal)
            {
            case SIGSEGV:
            case SIGBUS:
                return FaultKind::MemoryAccess;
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

        [[noreturn]] void Leave(FaultKind kind, uintptr_t address)
        {
            GuardFrame* frame = s_current;
            frame->kind = kind;
            frame->address = address;
            frame->frameCount = backtrace(frame->frames.data(), MaxFrames);
            siglongjmp(frame->target, 1);
        }

        void OnSignal(int signal, siginfo_t* info, void*)
        {
            if (s_current)
            {
                Leave(KindOf(signal), reinterpret_cast<uintptr_t>(info->si_addr));
            }
            sigaction(signal, &s_previousActions[static_cast<size_t>(signal)], nullptr);
            raise(signal);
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
            return true;
        }();
        static_cast<void>(installed);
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
            Leave(kind, 0);
        }
    }
}
