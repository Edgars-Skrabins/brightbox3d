#include "Core/Log.h"

#include "Core/EngineText.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <deque>
#include <iterator>
#include <numeric>

namespace DeimosForge::Core
{
    namespace
    {
        constexpr size_t MaxEntries = 10000;

        std::mutex& Mutex()
        {
            static std::mutex* mutex = new std::mutex();
            return *mutex;
        }

        struct LogState
        {
            std::deque<LogEntry> entries;
            uint64_t serial = 0;
            uint64_t revision = 0;
            uint64_t totalErrors = 0;
            std::function<void(const LogEntry&)> listener;
            int counts[static_cast<size_t>(LogSource::Count)][static_cast<size_t>(LogLevel::Count)] = {};
            bool echo = true;
        };

        LogState& State()
        {
            static LogState* state = new LogState();
            return *state;
        }

        int& CountOf(LogState& state, LogSource source, LogLevel level)
        {
            return state.counts[static_cast<size_t>(source)][static_cast<size_t>(level)];
        }

        std::string CurrentTimestamp()
        {
            auto now = std::chrono::system_clock::now();
            std::time_t time = std::chrono::system_clock::to_time_t(now);
            std::tm local{};
#if defined(_WIN32)
            localtime_s(&local, &time);
#else
            localtime_r(&time, &local);
#endif
            char buffer[16];
            std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", local.tm_hour, local.tm_min, local.tm_sec);
            return buffer;
        }
    }

    void Log::Info(const std::string& message)
    {
        Write(LogLevel::Info, message);
    }

    void Log::Warning(const std::string& message)
    {
        Write(LogLevel::Warning, message);
    }

    void Log::Error(const std::string& message)
    {
        Write(LogLevel::Error, message);
    }

    void Log::Write(LogLevel level, const std::string& message, LogSource source, LogCategory category, const std::string& file, int line)
    {
        LogEntry entry;
        entry.level = level;
        entry.source = source;
        entry.message = message;
        entry.timestamp = CurrentTimestamp();
        entry.category = category;
        entry.file = file;
        entry.line = line;
        if (std::function<void(const LogEntry&)> listener = Store(entry))
        {
            listener(entry);
        }
    }

    std::function<void(const LogEntry&)> Log::Store(LogEntry& entry)
    {
        std::lock_guard<std::mutex> lock(Mutex());
        LogState& state = State();
        entry.serial = ++state.serial;

        if (state.echo)
        {
            const char* labels[] = { Text(EngineText::LogLevelInfo), Text(EngineText::LogLevelWarning), Text(EngineText::LogLevelError) };
            std::FILE* stream = entry.level == LogLevel::Error ? stderr : stdout;
            if (entry.file.empty())
            {
                std::fprintf(stream, "[%s] [%s] %s\n", entry.timestamp.c_str(), labels[static_cast<int>(entry.level)], entry.message.c_str());
            }
            else
            {
                std::fprintf(stream, "[%s] [%s] %s:%d: %s\n", entry.timestamp.c_str(), labels[static_cast<int>(entry.level)], entry.file.c_str(), entry.line, entry.message.c_str());
            }
            std::fflush(stream);
        }

        CountOf(state, entry.source, entry.level)++;
        state.totalErrors += entry.level == LogLevel::Error ? 1 : 0;
        state.entries.push_back(entry);
        if (state.entries.size() > MaxEntries)
        {
            CountOf(state, state.entries.front().source, state.entries.front().level)--;
            state.entries.pop_front();
        }
        state.revision++;
        return state.listener;
    }

    void Log::ForEach(const std::function<void(const LogEntry&)>& visitor)
    {
        std::lock_guard<std::mutex> lock(Mutex());
        for (const LogEntry& entry : State().entries)
        {
            visitor(entry);
        }
    }

    void Log::Clear()
    {
        std::lock_guard<std::mutex> lock(Mutex());
        LogState& state = State();
        state.entries.clear();
        for (auto& levels : state.counts)
        {
            std::fill(std::begin(levels), std::end(levels), 0);
        }
        state.revision++;
    }

    uint64_t Log::Revision()
    {
        std::lock_guard<std::mutex> lock(Mutex());
        return State().revision;
    }

    int Log::Count(LogLevel level, LogSource source)
    {
        std::lock_guard<std::mutex> lock(Mutex());
        return CountOf(State(), source, level);
    }

    int Log::Count(LogSource source)
    {
        std::lock_guard<std::mutex> lock(Mutex());
        const auto& levels = State().counts[static_cast<size_t>(source)];
        return std::accumulate(std::begin(levels), std::end(levels), 0);
    }

    bool Log::HasErrors(LogSource source)
    {
        return Count(LogLevel::Error, source) > 0;
    }

    uint64_t Log::TotalErrors()
    {
        std::lock_guard<std::mutex> lock(Mutex());
        return State().totalErrors;
    }

    void Log::SetListener(std::function<void(const LogEntry&)> listener)
    {
        std::lock_guard<std::mutex> lock(Mutex());
        State().listener.swap(listener);
    }

    void Log::SetEcho(bool echo)
    {
        std::lock_guard<std::mutex> lock(Mutex());
        State().echo = echo;
    }
}
