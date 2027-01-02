#include "Runtime/ProfileReport.h"

#include "Core/EngineInfo.h"
#include "Platform/ProcessMemory.h"
#include "Runtime/ProfileReportSchema.h"
#include "Serialization/Json.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <numeric>
#include <thread>

namespace DeimosForge::Runtime
{
    namespace Schema = ProfileReportSchema;
    using Serialization::JsonDocument;
    using Serialization::JsonValue;

    namespace
    {
        constexpr size_t MaxWorstFrameScopes = 10;

        struct StatisticInfo
        {
            const char* name;
            uint32_t Rendering::RenderStatistics::* value;
        };

        constexpr StatisticInfo Statistics[] = {
            { "drawCalls", &Rendering::RenderStatistics::drawCalls },
            { "visibleObjects", &Rendering::RenderStatistics::visibleObjects },
            { "culledObjects", &Rendering::RenderStatistics::culledObjects },
            { "lights", &Rendering::RenderStatistics::lights },
            { "shadowCasters", &Rendering::RenderStatistics::shadowCasters },
            { "shadowViewsDrawn", &Rendering::RenderStatistics::shadowViewsDrawn },
            { "localShadowLights", &Rendering::RenderStatistics::localShadowLights },
            { "localShadowViews", &Rendering::RenderStatistics::localShadowViews },
        };

        static_assert(std::size(Statistics) * sizeof(uint32_t) == sizeof(Rendering::RenderStatistics));

        struct Summary
        {
            double mean = 0.0;
            double median = 0.0;
            double percentile95 = 0.0;
            double max = 0.0;
        };

        struct PathTime
        {
            std::string path;
            double milliseconds = 0.0;
        };

        void AddAt(std::vector<double>& values, size_t index, double value)
        {
            values.resize(std::max(values.size(), index + 1));
            values[index] += value;
        }

        Summary Summarize(std::vector<double> values, size_t frameCount)
        {
            values.resize(frameCount);
            std::ranges::sort(values);
            size_t middle = frameCount / 2;
            size_t rank95 = static_cast<size_t>(std::ceil(static_cast<double>(frameCount) * 0.95));
            return {
                .mean = std::accumulate(values.begin(), values.end(), 0.0) / static_cast<double>(frameCount),
                .median = frameCount % 2 == 0 ? (values[middle - 1] + values[middle]) / 2.0 : values[middle],
                .percentile95 = values[rank95 - 1],
                .max = values.back(),
            };
        }

        std::string JoinPath(const std::string& parent, const std::string& name)
        {
            return parent.empty() ? name : parent + "/" + name;
        }

        void CollectPathTimes(const std::vector<Core::ProfileNode>& nodes, const std::string& parentPath, std::vector<PathTime>& times)
        {
            for (const Core::ProfileNode& node : nodes)
            {
                std::string path = JoinPath(parentPath, node.name);
                times.push_back({ path, node.totalMilliseconds });
                CollectPathTimes(node.children, path, times);
            }
        }

        class ProfileDocument
        {
        public:
            ProfileDocument() { m_document.SetObject(); }

            JsonDocument& GetRoot() { return m_document; }

            template <typename T>
            void Add(JsonValue& object, const char* name, T value)
            {
                Serialization::SetMember(object, name, JsonValue(std::move(value)), m_document.GetAllocator());
            }

            void AddText(JsonValue& object, const char* name, const std::string& text)
            {
                Serialization::SetMember(object, name, Serialization::MakeString(text, m_document.GetAllocator()), m_document.GetAllocator());
            }

            void AddSummary(JsonValue& object, const Summary& summary)
            {
                Add(object, Schema::Mean, summary.mean);
                Add(object, Schema::Median, summary.median);
                Add(object, Schema::Percentile95, summary.percentile95);
                Add(object, Schema::Max, summary.max);
            }

            void AddTimes(const char* name, const std::vector<double>& values)
            {
                if (values.empty())
                {
                    return;
                }
                JsonValue times(rapidjson::kObjectType);
                AddSummary(times, Summarize(values, values.size()));
                Add(m_document, name, std::move(times));
            }

            void Append(JsonValue& list, JsonValue item) { list.PushBack(std::move(item), m_document.GetAllocator()); }

        private:
            JsonDocument m_document;
        };

        struct SummarizedEntry
        {
            double mean = 0.0;
            JsonValue json;
        };

        void AddLongestFirst(ProfileDocument& document, const char* name, std::vector<SummarizedEntry> entries)
        {
            std::ranges::sort(entries, std::greater<>(), &SummarizedEntry::mean);
            JsonValue list(rapidjson::kArrayType);
            for (SummarizedEntry& entry : entries)
            {
                document.Append(list, std::move(entry.json));
            }
            document.Add(document.GetRoot(), name, std::move(list));
        }

        JsonValue DescribeWorstFrame(ProfileDocument& document, const Core::ProfileFrame& frame)
        {
            std::vector<PathTime> times;
            CollectPathTimes(frame.nodes, {}, times);
            std::ranges::sort(times, std::greater<>(), &PathTime::milliseconds);
            times.resize(std::min(times.size(), MaxWorstFrameScopes));
            JsonValue scopes(rapidjson::kArrayType);
            for (const PathTime& time : times)
            {
                JsonValue scope(rapidjson::kObjectType);
                document.AddText(scope, Schema::Path, time.path);
                document.Add(scope, Schema::Milliseconds, time.milliseconds);
                document.Append(scopes, std::move(scope));
            }
            JsonValue worst(rapidjson::kObjectType);
            document.Add(worst, Schema::Frame, frame.number);
            document.Add(worst, Schema::Cpu, frame.cpuMilliseconds);
            document.Add(worst, Schema::Scopes, std::move(scopes));
            return worst;
        }

        JsonValue DescribeMemory(ProfileDocument& document, const std::optional<uint64_t>& gpuMemory)
        {
            JsonValue memory(rapidjson::kObjectType);
            if (std::optional<Platform::ProcessMemoryUsage> process = Platform::ProcessMemory())
            {
                document.Add(memory, Schema::Process, process->current);
                document.Add(memory, Schema::ProcessPeak, process->peak);
            }
            if (gpuMemory)
            {
                document.Add(memory, Schema::Gpu, *gpuMemory);
            }
            return memory;
        }

        JsonValue DescribeStatistics(ProfileDocument& document, const std::vector<Rendering::RenderStatistics>& frames)
        {
            JsonValue medians(rapidjson::kObjectType);
            for (const StatisticInfo& statistic : Statistics)
            {
                std::vector<double> values;
                std::ranges::transform(frames, std::back_inserter(values), [&](const Rendering::RenderStatistics& frame) { return frame.*statistic.value; });
                if (!values.empty())
                {
                    document.Add(medians, statistic.name, Summarize(values, values.size()).median);
                }
            }
            return medians;
        }
    }

    void ProfileReport::AddFrame(const Core::ProfileFrame& frame)
    {
        if (++m_deliveredFrames <= WarmupFrames)
        {
            return;
        }
        if (frame.gpuMilliseconds)
        {
            for (const Core::ProfileGpuPass& pass : frame.gpuPasses)
            {
                AddAt(m_gpuPasses[pass.name], m_gpu.size(), pass.milliseconds);
            }
            m_gpu.push_back(*frame.gpuMilliseconds);
        }
        AddScopes(frame.nodes, {});
        m_cpu.push_back(frame.cpuMilliseconds);
        m_gpuWait.push_back(frame.gpuWaitMilliseconds);
        if (!m_worstFrame || frame.cpuMilliseconds > m_worstFrame->cpuMilliseconds)
        {
            m_worstFrame = frame;
        }
    }

    void ProfileReport::AddScopes(const std::vector<Core::ProfileNode>& nodes, const std::string& parentPath)
    {
        for (const Core::ProfileNode& node : nodes)
        {
            std::string path = JoinPath(parentPath, node.name);
            ScopeTimes& scope = m_scopes[{ path, node.thread }];
            AddAt(scope.totals, m_cpu.size(), node.totalMilliseconds);
            scope.ownSum += node.ownMilliseconds;
            scope.callSum += node.calls;
            AddScopes(node.children, path);
        }
    }

    void ProfileReport::AddStatistics(const Rendering::RenderStatistics& statistics)
    {
        if (++m_renderedFrames > WarmupFrames)
        {
            m_statistics.push_back(statistics);
        }
    }

    bool ProfileReport::Save(const std::filesystem::path& path, const ProfiledRun& run) const
    {
        ProfileDocument document;
        JsonDocument& root = document.GetRoot();
        document.Add(root, Schema::Version, Schema::CurrentVersion);
        document.AddText(root, Schema::EngineVersion, Core::EngineVersion);
        JsonValue machine(rapidjson::kObjectType);
        document.AddText(machine, Schema::Device, run.device);
        document.Add(machine, Schema::Cores, std::thread::hardware_concurrency());
        document.Add(root, Schema::Machine, std::move(machine));
        document.AddText(root, Schema::BuildType, DEIMOS_BUILD_TYPE);
        document.AddText(root, Schema::Level, run.level);
        document.Add(root, Schema::Frames, static_cast<uint64_t>(m_cpu.size()));
        document.AddTimes(Schema::Cpu, m_cpu);
        document.AddTimes(Schema::Gpu, m_gpu);
        document.AddTimes(Schema::WaitForGpu, m_gpuWait);

        std::vector<SummarizedEntry> scopes;
        for (const auto& [key, times] : m_scopes)
        {
            Summary summary = Summarize(times.totals, m_cpu.size());
            JsonValue scope(rapidjson::kObjectType);
            document.AddText(scope, Schema::Path, key.first);
            document.AddText(scope, Schema::Thread, key.second);
            document.Add(scope, Schema::Calls, times.callSum / static_cast<double>(m_cpu.size()));
            document.AddSummary(scope, summary);
            document.Add(scope, Schema::OwnMean, times.ownSum / static_cast<double>(m_cpu.size()));
            scopes.push_back({ summary.mean, std::move(scope) });
        }
        AddLongestFirst(document, Schema::Scopes, std::move(scopes));

        std::vector<SummarizedEntry> passes;
        for (const auto& [name, times] : m_gpuPasses)
        {
            Summary summary = Summarize(times, m_gpu.size());
            JsonValue pass(rapidjson::kObjectType);
            document.AddText(pass, Schema::Name, name);
            document.AddSummary(pass, summary);
            passes.push_back({ summary.mean, std::move(pass) });
        }
        AddLongestFirst(document, Schema::GpuPasses, std::move(passes));

        document.Add(root, Schema::Statistics, DescribeStatistics(document, m_statistics));
        document.Add(root, Schema::Memory, DescribeMemory(document, run.gpuMemory));
        if (m_worstFrame)
        {
            document.Add(root, Schema::WorstFrame, DescribeWorstFrame(document, *m_worstFrame));
        }
        return Serialization::SaveJsonFile(path, root);
    }
}
