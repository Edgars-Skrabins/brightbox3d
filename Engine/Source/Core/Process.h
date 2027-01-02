#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace DeimosForge::Core
{
    struct ProcessResult
    {
        int exitCode = -1;
        std::string output;
        bool started = false;
        bool terminated = false;
    };

    enum class ProcessConsole
    {
        Default,
        Utf8
    };

    class ProcessHandle
    {
    public:
        ProcessHandle() = default;
        ProcessHandle(const ProcessHandle&) = delete;
        ProcessHandle& operator=(const ProcessHandle&) = delete;

        void Terminate();
        void Kill();
        bool IsTerminated() const { return m_terminated.load(); }

    private:
        friend class Process;

        bool Attach(std::intptr_t native);
        void Detach();

        std::mutex m_mutex;
        std::atomic<bool> m_terminated{ false };
        std::intptr_t m_native = 0;
    };

    class Process
    {
    public:
        static uint32_t CurrentId();
        static bool IsRunning(uint32_t id);
        static std::vector<std::string> CurrentEnvironment();
        static ProcessResult Run(const std::vector<std::string>& arguments, const std::filesystem::path& workingDirectory = {}, ProcessHandle* handle = nullptr, ProcessConsole console = ProcessConsole::Default, const std::vector<std::string>& environment = {});
    };

    class AsyncProcess
    {
    public:
        AsyncProcess() = default;
        ~AsyncProcess();

        AsyncProcess(const AsyncProcess&) = delete;
        AsyncProcess& operator=(const AsyncProcess&) = delete;

        void Start(std::vector<std::vector<std::string>> commands, const std::filesystem::path& workingDirectory = {}, ProcessConsole console = ProcessConsole::Default, std::vector<std::string> environment = {});
        bool IsRunning() const { return m_running.load(); }
        bool HasResult() const { return m_finished.load(); }
        ProcessResult TakeResult();
        bool Terminate(std::chrono::milliseconds timeout);

    private:
        std::unique_ptr<ProcessHandle> m_handle;
        std::thread m_thread;
        std::atomic<bool> m_running{ false };
        std::atomic<bool> m_finished{ false };
        std::mutex m_mutex;
        ProcessResult m_result;
    };
}
