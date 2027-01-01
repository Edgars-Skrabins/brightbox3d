#include "Core/Assert.h"

#include "Core/EngineText.h"
#include "Core/FaultGuard.h"
#include "Core/Log.h"

#include <cstdlib>

namespace DeimosForge::Core
{
    void AssertionFailed(const char* expression, const std::string& message, const char* file, int line)
    {
        Log::Write(LogLevel::Error, Text(EngineText::AssertionFailed, expression, message), LogSource::Engine, LogCategory::Assert, file, line);
        FaultGuard::Raise(FaultKind::Assertion);
        std::abort();
    }
}
