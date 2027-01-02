#pragma once

#include "Core/Profiler.h"
#include "Rendering/RenderStatistics.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace DeimosForge::Runtime
{
    struct ProfiledRun
    {
        std::string device;
        std::string level;
        std::optional<uint64_t> gpuMemory;
    };

    class ProfileReport
    {
    public:
        static constexpr int WarmupFrames = 60;

        void AddFrame(const Core::ProfileFrame& frame);
        void AddStatistics(const Rendering::RenderStatistics& statistics);
        bool Save(const std::filesystem::path& path, const ProfiledRun& run) const;

    private:
        struct ScopeTimes
        {
            std::vector<double> totals;
            double ownSum = 0.0;
            double callSum = 0.0;
        };

        void AddScopes(const std::vector<Core::ProfileNode>& nodes, const std::string& parentPath);

        int m_deliveredFrames = 0;
        int m_renderedFrames = 0;
        std::vector<double> m_cpu;
        std::vector<double> m_gpu;
        std::vector<double> m_gpuWait;
        std::map<std::pair<std::string, std::string>, ScopeTimes> m_scopes;
        std::map<std::string, std::vector<double>> m_gpuPasses;
        std::vector<Rendering::RenderStatistics> m_statistics;
        std::optional<Core::ProfileFrame> m_worstFrame;
    };
}
