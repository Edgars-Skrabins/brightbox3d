#include "Core/FaultGuardPlatform.h"

#include <windows.h>

#include <array>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <malloc.h>
#include <utility>
#include <vector>

namespace DeimosForge::Core::FaultGuardPlatform
{
    namespace
    {
        constexpr DWORD RaisedFaultCode = 0xE0425833;
        constexpr DWORD CppExceptionCode = 0xE06D7363;
        constexpr ULONG StackReserve = 64 * 1024;
        constexpr DWORD MaxFrames = 48;
        constexpr DWORD AccessAddressParameter = 1;

        struct FaultRecord
        {
            DWORD code = 0;
            uintptr_t instruction = 0;
            uintptr_t accessAddress = 0;
            FaultKind raisedKind = FaultKind::Unknown;
            std::array<void*, MaxFrames> frames{};
            USHORT frameCount = 0;
        };

        _purecall_handler s_previousPureCall = nullptr;
        thread_local std::terminate_handler s_previousTerminate = nullptr;
        thread_local bool s_isTerminating = false;
        thread_local std::array<void*, MaxFrames> s_throwFrames{};
        thread_local USHORT s_throwFrameCount = 0;
        thread_local _invalid_parameter_handler s_previousInvalidParameter = nullptr;

        void OnPureCall()
        {
            FaultGuard::Raise(FaultKind::PureVirtualCall);
            if (s_previousPureCall)
            {
                s_previousPureCall();
            }
        }

        void OnTerminate()
        {
            s_isTerminating = FaultGuard::IsActive();
            if (s_isTerminating)
            {
                return;
            }
            if (s_previousTerminate)
            {
                s_previousTerminate();
            }
            std::abort();
        }

        void OnInvalidParameter(const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t reserved)
        {
            FaultGuard::Raise(FaultKind::InvalidParameter);
            if (s_previousInvalidParameter)
            {
                s_previousInvalidParameter(expression, function, file, line, reserved);
                return;
            }
            _invoke_watson(expression, function, file, line, reserved);
        }

        void OnAbort(int)
        {
            std::signal(SIGABRT, OnAbort);
            FaultGuard::Raise(std::exchange(s_isTerminating, false) ? FaultKind::Terminate : FaultKind::Abort);
            std::signal(SIGABRT, SIG_DFL);
        }

        LONG CALLBACK RecordThrow(EXCEPTION_POINTERS* pointers)
        {
            if (pointers->ExceptionRecord->ExceptionCode == CppExceptionCode)
            {
                s_throwFrameCount = RtlCaptureStackBackTrace(0, MaxFrames, s_throwFrames.data(), nullptr);
            }
            return EXCEPTION_CONTINUE_SEARCH;
        }

        LONG Capture(const EXCEPTION_POINTERS* pointers, FaultRecord& record)
        {
            const EXCEPTION_RECORD& exception = *pointers->ExceptionRecord;
            if (exception.ExceptionCode == CppExceptionCode)
            {
                return EXCEPTION_CONTINUE_SEARCH;
            }
            record.code = exception.ExceptionCode;
            record.instruction = reinterpret_cast<uintptr_t>(exception.ExceptionAddress);
            if (exception.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && exception.NumberParameters > AccessAddressParameter)
            {
                record.accessAddress = exception.ExceptionInformation[AccessAddressParameter];
            }
            if (exception.ExceptionCode == RaisedFaultCode && exception.NumberParameters > 0)
            {
                record.raisedKind = static_cast<FaultKind>(exception.ExceptionInformation[0]);
            }
            record.frameCount = RtlCaptureStackBackTrace(0, MaxFrames, record.frames.data(), nullptr);
            return EXCEPTION_EXECUTE_HANDLER;
        }

        StepResult InvokeProtected(Step step, void* context, FaultRecord& record)
        {
            __try
            {
                step(context);
                return StepResult::Completed;
            }
            __except (Capture(GetExceptionInformation(), record))
            {
                return StepResult::Faulted;
            }
        }

        FaultKind KindOf(const FaultRecord& record)
        {
            switch (record.code)
            {
            case RaisedFaultCode:
                return record.raisedKind;
            case EXCEPTION_ACCESS_VIOLATION:
            case EXCEPTION_IN_PAGE_ERROR:
            case EXCEPTION_DATATYPE_MISALIGNMENT:
            case EXCEPTION_GUARD_PAGE:
                return FaultKind::MemoryAccess;
            case EXCEPTION_STACK_OVERFLOW:
                return FaultKind::StackOverflow;
            case EXCEPTION_INT_DIVIDE_BY_ZERO:
            case EXCEPTION_INT_OVERFLOW:
            case EXCEPTION_FLT_DIVIDE_BY_ZERO:
            case EXCEPTION_FLT_INVALID_OPERATION:
            case EXCEPTION_FLT_OVERFLOW:
                return FaultKind::Arithmetic;
            case EXCEPTION_ILLEGAL_INSTRUCTION:
            case EXCEPTION_PRIV_INSTRUCTION:
            case EXCEPTION_BREAKPOINT:
                return FaultKind::IllegalInstruction;
            default:
                return FaultKind::Unknown;
            }
        }
    }

    void PrepareThread()
    {
        thread_local bool prepared = false;
        if (prepared)
        {
            return;
        }
        prepared = true;
        static const bool processPrepared = []
        {
            s_previousPureCall = _set_purecall_handler(OnPureCall);
            std::signal(SIGABRT, OnAbort);
            AddVectoredExceptionHandler(0, RecordThrow);
            return true;
        }();
        static_cast<void>(processPrepared);
        s_previousTerminate = std::set_terminate(OnTerminate);
        s_previousInvalidParameter = _set_thread_local_invalid_parameter_handler(OnInvalidParameter);
        ULONG reserve = StackReserve;
        SetThreadStackGuarantee(&reserve);
    }

    StepResult Invoke(Step step, void* context, Fault& fault)
    {
        FaultRecord record;
        if (InvokeProtected(step, context, record) == StepResult::Completed)
        {
            return StepResult::Completed;
        }
        if (record.code == EXCEPTION_STACK_OVERFLOW)
        {
            _resetstkoflw();
        }
        fault.kind = KindOf(record);
        fault.address = fault.kind == FaultKind::MemoryAccess ? record.accessAddress : record.instruction;
        fault.frames.push_back(reinterpret_cast<void*>(record.instruction));
        fault.frames.insert(fault.frames.end(), record.frames.begin(), record.frames.begin() + record.frameCount);
        return StepResult::Faulted;
    }

    void Raise(FaultKind kind)
    {
        ULONG_PTR argument = static_cast<ULONG_PTR>(kind);
        RaiseException(RaisedFaultCode, EXCEPTION_NONCONTINUABLE, 1, &argument);
    }

    std::vector<void*> CurrentExceptionFrames()
    {
        return std::vector<void*>(s_throwFrames.begin(), s_throwFrames.begin() + s_throwFrameCount);
    }
}
