#include "Core/Profiler.h"

#include "Core/ProfileMarkers.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <set>
#include <string_view>
#include <utility>

namespace DeimosForge::Core
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        constexpr const char* MainThreadName = "Main";
        constexpr const char* UnnamedThreadName = "Worker";

        struct ProfileSample
        {
            const char* name = nullptr;
            uint64_t order = 0;
            Clock::time_point start;
            Clock::time_point end;
        };

        struct ThreadSamples
        {
            std::mutex mutex;
            std::string name;
            std::vector<ProfileSample> samples;
            std::vector<ProfileSample> finished;
        };

        struct PendingFrame
        {
            ProfileFrame frame;
            int missingGpuFrames = 0;
        };

        std::atomic<bool> s_isRecording = false;

        struct ProfilerState
        {
            std::vector<ProfileRecorder*> recorders;
            Clock::time_point frameStart;

            std::mutex threadMutex;
            std::vector<std::shared_ptr<ThreadSamples>> threads;
            std::set<std::string> keptNames;

            std::mutex frameMutex;
            uint64_t frameNumber = 0;
            std::deque<PendingFrame> frames;
        };

        ProfilerState& State()
        {
            static ProfilerState* state = new ProfilerState();
            return *state;
        }

        thread_local std::string s_threadName = UnnamedThreadName;
        thread_local std::shared_ptr<ThreadSamples> s_samples;
        thread_local uint64_t s_order = 0;

        ThreadSamples& CurrentSamples()
        {
            if (!s_samples)
            {
                s_samples = std::make_shared<ThreadSamples>();
                s_samples->name = s_threadName;
                std::lock_guard<std::mutex> lock(State().threadMutex);
                State().threads.push_back(s_samples);
            }
            return *s_samples;
        }

        double Milliseconds(Clock::duration duration)
        {
            return std::chrono::duration<double, std::milli>(duration).count();
        }

        ProfileNode& FindOrAdd(std::vector<ProfileNode>& nodes, const char* name, const std::string& thread)
        {
            auto it = std::ranges::find_if(nodes, [&](const ProfileNode& node) { return node.name == name && node.thread == thread; });
            return it != nodes.end() ? *it : nodes.emplace_back(ProfileNode{ .name = name, .thread = thread });
        }

        void AddSamples(std::vector<ProfileNode>& roots, const std::vector<ProfileSample>& samples, const std::string& thread)
        {
            struct Ancestor
            {
                uint64_t order;
                ProfileNode* node;
            };

            std::vector<Ancestor> ancestors;
            for (auto sample = samples.rbegin(); sample != samples.rend(); ++sample)
            {
                while (!ancestors.empty() && ancestors.back().order > sample->order)
                {
                    ancestors.pop_back();
                }
                double duration = Milliseconds(sample->end - sample->start);
                ProfileNode& node = FindOrAdd(ancestors.empty() ? roots : ancestors.back().node->children, sample->name, thread);
                node.totalMilliseconds += duration;
                node.ownMilliseconds += duration;
                ++node.calls;
                if (!ancestors.empty())
                {
                    ancestors.back().node->ownMilliseconds -= duration;
                }
                ancestors.push_back({ sample->order, &node });
            }
        }

        void SortLongestFirst(std::vector<ProfileNode>& nodes)
        {
            std::ranges::sort(nodes, std::greater<>(), &ProfileNode::totalMilliseconds);
            for (ProfileNode& node : nodes)
            {
                SortLongestFirst(node.children);
            }
        }

        double SumWaits(const std::vector<ProfileNode>& nodes)
        {
            double sum = 0.0;
            for (const ProfileNode& node : nodes)
            {
                sum += node.name == ProfileMarkers::WaitForGpu.name ? node.totalMilliseconds : SumWaits(node.children);
            }
            return sum;
        }

        std::vector<ProfileNode> TakeNodes(ProfilerState& state)
        {
            std::vector<ProfileNode> nodes;
            std::lock_guard<std::mutex> lock(state.threadMutex);
            std::erase_if(state.threads, [&](const std::shared_ptr<ThreadSamples>& thread)
            {
                bool hasEnded = thread.use_count() == 1;
                {
                    std::lock_guard<std::mutex> threadLock(thread->mutex);
                    thread->samples.swap(thread->finished);
                }
                AddSamples(nodes, thread->finished, thread == s_samples ? MainThreadName : thread->name);
                thread->finished.clear();
                return hasEnded;
            });
            state.keptNames.clear();
            SortLongestFirst(nodes);
            return nodes;
        }

        void DiscardSamples(ProfilerState& state)
        {
            std::lock_guard<std::mutex> lock(state.threadMutex);
            for (const std::shared_ptr<ThreadSamples>& thread : state.threads)
            {
                std::lock_guard<std::mutex> threadLock(thread->mutex);
                thread->samples.clear();
            }
            state.keptNames.clear();
        }

        void AddGpuPass(std::vector<ProfileGpuPass>& passes, ProfileGpuPass&& added)
        {
            auto it = std::ranges::find(passes, added.name, &ProfileGpuPass::name);
            if (it == passes.end())
            {
                passes.push_back(std::move(added));
                return;
            }
            it->milliseconds += added.milliseconds;
        }

        void AddFrame(ProfilerState& state)
        {
            state.frames.emplace_back().frame.number = ++state.frameNumber;
        }

        ProfileFrame TakeFirstFrame(ProfilerState& state)
        {
            PendingFrame first = std::move(state.frames.front());
            state.frames.pop_front();
            if (first.missingGpuFrames > 0)
            {
                first.frame.gpuMilliseconds.reset();
                first.frame.gpuPasses.clear();
            }
            return std::move(first.frame);
        }

        bool IsFinished(const ProfilerState& state, const PendingFrame& pending)
        {
            return pending.missingGpuFrames == 0 || state.frameNumber - pending.frame.number > Profiler::MaxGpuDelay;
        }
    }

    bool Profiler::IsRecording()
    {
        return s_isRecording.load(std::memory_order_relaxed);
    }

    void Profiler::EndFrame()
    {
        if (!IsRecording())
        {
            return;
        }
        ProfilerState& state = State();
        double duration = Milliseconds(Clock::now() - state.frameStart);
        std::vector<ProfileNode> nodes = TakeNodes(state);
        std::vector<ProfileFrame> finished;
        {
            std::lock_guard<std::mutex> lock(state.frameMutex);
            ProfileFrame& current = state.frames.back().frame;
            current.gpuWaitMilliseconds = SumWaits(nodes);
            current.cpuMilliseconds = duration - current.gpuWaitMilliseconds;
            current.nodes = std::move(nodes);
            AddFrame(state);
            while (state.frames.size() > 1 && IsFinished(state, state.frames.front()))
            {
                finished.push_back(TakeFirstFrame(state));
            }
        }
        Deliver(finished);
        state.frameStart = Clock::now();
    }

    void Profiler::Flush()
    {
        ProfilerState& state = State();
        std::vector<ProfileFrame> remaining;
        {
            std::lock_guard<std::mutex> lock(state.frameMutex);
            while (state.frames.size() > 1)
            {
                remaining.push_back(TakeFirstFrame(state));
            }
        }
        Deliver(remaining);
    }

    void Profiler::Deliver(const std::vector<ProfileFrame>& frames)
    {
        for (const ProfileFrame& frame : frames)
        {
            for (const ProfileRecorder* recorder : State().recorders)
            {
                recorder->m_onFrame(frame);
            }
        }
    }

    void Profiler::NameThread(const std::string& name)
    {
        s_threadName = name;
        s_samples.reset();
    }

    void Profiler::KeepNames()
    {
        if (!IsRecording())
        {
            return;
        }
        ProfilerState& state = State();
        std::lock_guard<std::mutex> lock(state.threadMutex);
        for (const std::shared_ptr<ThreadSamples>& thread : state.threads)
        {
            std::lock_guard<std::mutex> threadLock(thread->mutex);
            for (ProfileSample& sample : thread->samples)
            {
                sample.name = state.keptNames.insert(sample.name).first->c_str();
            }
        }
    }

    uint64_t Profiler::BeginGpuFrame()
    {
        ProfilerState& state = State();
        std::lock_guard<std::mutex> lock(state.frameMutex);
        ++state.frames.back().missingGpuFrames;
        return state.frameNumber;
    }

    void Profiler::AddGpuFrame(ProfileGpuFrame added)
    {
        ProfilerState& state = State();
        std::lock_guard<std::mutex> lock(state.frameMutex);
        auto it = std::ranges::find_if(state.frames, [&](const PendingFrame& pending) { return pending.frame.number == added.number; });
        if (it == state.frames.end())
        {
            return;
        }
        --it->missingGpuFrames;
        it->frame.gpuMilliseconds = it->frame.gpuMilliseconds.value_or(0.0) + added.milliseconds;
        for (ProfileGpuPass& pass : added.passes)
        {
            AddGpuPass(it->frame.gpuPasses, std::move(pass));
        }
    }

    void ProfileScope::Begin(const ProfileMarker& marker)
    {
        m_name = marker.name;
        m_order = ++s_order;
        m_start = Clock::now();
    }

    void ProfileScope::End() const
    {
        Clock::time_point end = Clock::now();
        ThreadSamples& thread = CurrentSamples();
        std::lock_guard<std::mutex> lock(thread.mutex);
        thread.samples.push_back({ m_name, m_order, m_start, end });
    }

    ProfileRecorder::ProfileRecorder(Callback onFrame) : m_onFrame(std::move(onFrame))
    {
        ProfilerState& state = State();
        if (state.recorders.empty())
        {
            DiscardSamples(state);
            {
                std::lock_guard<std::mutex> lock(state.frameMutex);
                AddFrame(state);
            }
            state.frameStart = Clock::now();
            s_isRecording.store(true, std::memory_order_relaxed);
        }
        state.recorders.push_back(this);
    }

    ProfileRecorder::~ProfileRecorder()
    {
        ProfilerState& state = State();
        std::erase(state.recorders, this);
        if (state.recorders.empty())
        {
            s_isRecording.store(false, std::memory_order_relaxed);
            std::lock_guard<std::mutex> lock(state.frameMutex);
            state.frames.clear();
        }
    }
}
