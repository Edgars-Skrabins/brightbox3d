#include "Reflection/GameErrors.h"

#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/StringUtils.h"
#include "Core/SymbolLookup.h"

#include <mutex>
#include <optional>
#include <set>

namespace DeimosForge::Reflection
{
    namespace
    {
        constexpr size_t MaxPendingErrors = 256;
        constexpr const char* KeySeparator = "\n";

        struct ErrorState
        {
            std::mutex mutex;
            std::vector<GameError> pending;
            std::set<std::string> reported;
            std::filesystem::path sourceRoot;
            size_t faultCount = 0;
        };

        ErrorState& State()
        {
            static ErrorState* state = new ErrorState();
            return *state;
        }

        std::string KeyOf(const GameError& error)
        {
            return error.object.id.ToString() + KeySeparator + error.typeName + KeySeparator + GameCallbackName(error.callback) + KeySeparator + error.message;
        }

        std::string Describe(const GameError& error)
        {
            if (error.callback == GameCallback::Count)
            {
                return Core::Text(Core::EngineText::GameCodeFailed, error.message);
            }
            if (error.object.name.empty() || error.object.name == error.typeName)
            {
                return Core::Text(Core::EngineText::GameTypeFailed, error.typeName, GameCallbackName(error.callback), error.message);
            }
            return Core::Text(Core::EngineText::GameObjectFailed, error.typeName, GameCallbackName(error.callback), error.object.name, error.message);
        }

        std::string ComparablePath(const std::filesystem::path& path)
        {
            return Core::ToLower(Core::FileSystem::ToGenericString(path));
        }

        std::optional<Core::SourceLocation> FindGameSource(const std::vector<void*>& frames, const std::filesystem::path& root)
        {
            if (root.empty() || frames.empty())
            {
                return std::nullopt;
            }
            std::string prefix = ComparablePath(root);
            for (const Core::SourceLocation& location : Core::FindSourceLocations(frames))
            {
                if (Core::StartsWith(ComparablePath(location.file), prefix))
                {
                    return location;
                }
            }
            return std::nullopt;
        }
    }

    void GameErrors::SetSourceRoot(const std::filesystem::path& root)
    {
        ErrorState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        state.sourceRoot = root;
    }

    void GameErrors::ReportFault(const Core::Fault& fault, GameError error)
    {
        std::filesystem::path root;
        {
            ErrorState& state = State();
            std::lock_guard<std::mutex> lock(state.mutex);
            root = state.sourceRoot;
            ++state.faultCount;
        }
        error.kind = GameErrorKind::Fault;
        error.message = Core::DescribeFault(fault);
        if (std::optional<Core::SourceLocation> location = FindGameSource(fault.frames, root))
        {
            error.file = location->file;
            error.line = location->line;
            error.message = Core::Text(Core::EngineText::FaultInFunction, error.message, location->function);
        }
        Report(std::move(error));
    }

    void GameErrors::ReportException(const std::vector<void*>& frames, GameError error)
    {
        std::filesystem::path root;
        {
            ErrorState& state = State();
            std::lock_guard<std::mutex> lock(state.mutex);
            if (state.reported.contains(KeyOf(error)))
            {
                return;
            }
            root = state.sourceRoot;
        }
        if (std::optional<Core::SourceLocation> location = FindGameSource(frames, root))
        {
            error.file = location->file;
            error.line = location->line;
        }
        Report(std::move(error));
    }

    void GameErrors::Report(GameError error)
    {
        {
            ErrorState& state = State();
            std::lock_guard<std::mutex> lock(state.mutex);
            if (!state.reported.insert(KeyOf(error)).second)
            {
                return;
            }
            if (state.pending.size() < MaxPendingErrors)
            {
                state.pending.push_back(error);
            }
        }
        Core::Log::Write(Core::LogLevel::Error, Describe(error), Core::LogSource::Game, Core::LogCategory::Game, error.file, error.line);
    }

    std::vector<GameError> GameErrors::Take()
    {
        ErrorState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        std::vector<GameError> errors;
        errors.swap(state.pending);
        return errors;
    }

    size_t GameErrors::GetFaultCount()
    {
        ErrorState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        return state.faultCount;
    }

    void GameErrors::ForgetReported()
    {
        ErrorState& state = State();
        std::lock_guard<std::mutex> lock(state.mutex);
        state.reported.clear();
    }
}
