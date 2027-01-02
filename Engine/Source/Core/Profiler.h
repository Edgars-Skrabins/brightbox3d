#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace DeimosForge::Core
{
    struct ProfileMarker
    {
        const char* name = nullptr;
    };

    struct ProfileNode
    {
        std::string name;
        std::string thread;
        double totalMilliseconds = 0.0;
        double ownMilliseconds = 0.0;
        int calls = 0;
        std::vector<ProfileNode> children;
    };

    struct ProfileGpuPass
    {
        std::string name;
        double milliseconds = 0.0;
    };

    struct ProfileGpuFrame
    {
        uint64_t number = 0;
        double milliseconds = 0.0;
        std::vector<ProfileGpuPass> passes;
    };

    struct ProfileFrame
    {
        uint64_t number = 0;
        double cpuMilliseconds = 0.0;
        double gpuWaitMilliseconds = 0.0;
        std::optional<double> gpuMilliseconds;
        std::vector<ProfileNode> nodes;
        std::vector<ProfileGpuPass> gpuPasses;
    };

    class Profiler
    {
    public:
        static constexpr uint64_t MaxGpuDelay = 8;

        static bool IsRecording();
        static void EndFrame();
        static void Flush();
        static void NameThread(const std::string& name);
        static ProfileNode* GetOpenScope();
        static void SetOpenScope(ProfileNode* scope);
        static uint64_t BeginGpuFrame();
        static void AddGpuFrame(ProfileGpuFrame added);

    private:
        static void Deliver(const std::vector<ProfileFrame>& frames);
    };

    class ProfileScope
    {
    public:
        explicit ProfileScope(const ProfileMarker& marker)
        {
            if (Profiler::IsRecording())
            {
                Begin(marker);
            }
        }

        ~ProfileScope()
        {
            if (m_node)
            {
                End();
            }
        }

        ProfileScope(const ProfileScope&) = delete;
        ProfileScope& operator=(const ProfileScope&) = delete;

    private:
        void Begin(const ProfileMarker& marker);
        void End() const;

        ProfileNode* m_node = nullptr;
        ProfileNode* m_parent = nullptr;
        std::chrono::steady_clock::time_point m_start;
    };

    class ProfileRecorder
    {
    public:
        using Callback = std::function<void(const ProfileFrame&)>;

        explicit ProfileRecorder(Callback onFrame);
        ~ProfileRecorder();

        ProfileRecorder(const ProfileRecorder&) = delete;
        ProfileRecorder& operator=(const ProfileRecorder&) = delete;

    private:
        friend class Profiler;

        Callback m_onFrame;
    };
}
