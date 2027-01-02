#include "Core/FaultGuard.h"

#include "Core/EngineText.h"
#include "Core/FaultGuardPlatform.h"
#include "Core/Profiler.h"

#include <array>
#include <exception>

namespace DeimosForge::Core
{
    namespace
    {
        thread_local bool s_isActive = false;

        class ActiveScope
        {
        public:
            ActiveScope() : m_previous(s_isActive) { s_isActive = true; }
            ~ActiveScope() { s_isActive = m_previous; }

            ActiveScope(const ActiveScope&) = delete;
            ActiveScope& operator=(const ActiveScope&) = delete;

        private:
            bool m_previous;
        };

        constexpr std::array<EngineText, static_cast<size_t>(FaultKind::Count)> FaultTexts = {
            EngineText::FaultMemoryAccess,
            EngineText::FaultStackOverflow,
            EngineText::FaultArithmetic,
            EngineText::FaultIllegalInstruction,
            EngineText::FaultAssertion,
            EngineText::FaultPureVirtualCall,
            EngineText::FaultInvalidParameter,
            EngineText::FaultTerminate,
            EngineText::FaultAbort,
            EngineText::FaultException,
            EngineText::FaultUnknown
        };
    }

    bool FaultGuard::IsActive()
    {
        return s_isActive;
    }

    void FaultGuard::Raise(FaultKind kind)
    {
        if (s_isActive)
        {
            FaultGuardPlatform::Raise(kind);
        }
    }

    std::vector<void*> FaultGuard::CurrentExceptionFrames()
    {
        return FaultGuardPlatform::CurrentExceptionFrames();
    }

    std::optional<Fault> FaultGuard::RunStep(Step step, void* context)
    {
        FaultGuardPlatform::PrepareThread();
        ActiveScope scope;
        ProfileNode* openScope = Profiler::GetOpenScope();
        Fault fault;
        try
        {
            if (FaultGuardPlatform::Invoke(step, context, fault) == FaultGuardPlatform::StepResult::Completed)
            {
                return std::nullopt;
            }
        }
        catch (const std::exception& exception)
        {
            fault.kind = FaultKind::Exception;
            fault.detail = exception.what();
        }
        catch (...)
        {
            fault.kind = FaultKind::Exception;
        }
        Profiler::SetOpenScope(openScope);
        return fault;
    }

    std::string DescribeFault(const Fault& fault)
    {
        std::string text = Text(FaultTexts[static_cast<size_t>(fault.kind)]);
        if (fault.kind == FaultKind::MemoryAccess)
        {
            return Text(EngineText::FaultAtAddress, text, fault.address);
        }
        return fault.detail.empty() ? text : Text(EngineText::FaultWithDetail, text, fault.detail);
    }
}
