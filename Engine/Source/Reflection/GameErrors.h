#pragma once

#include "Core/FaultGuard.h"
#include "Reflection/GameCallback.h"
#include "Reflection/ObjectIdentity.h"

#include <filesystem>
#include <string>
#include <vector>

namespace DeimosForge::Reflection
{
    enum class GameErrorKind
    {
        Exception,
        Fault
    };

    struct GameError
    {
        GameErrorKind kind = GameErrorKind::Exception;
        ObjectIdentity object;
        std::string typeName;
        GameCallback callback = GameCallback::Count;
        std::string message;
        std::string file;
        int line = 0;
    };

    class GameErrors
    {
    public:
        static void Report(GameError error);
        static void ReportFault(const Core::Fault& fault, GameError error);
        static void ReportException(const std::vector<void*>& frames, GameError error);
        static std::vector<GameError> Take();
        static void ForgetReported();
        static size_t GetFaultCount();
        static void SetSourceRoot(const std::filesystem::path& root);
    };
}
