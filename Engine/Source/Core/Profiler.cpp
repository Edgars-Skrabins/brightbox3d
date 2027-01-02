#include "Core/Profiler.h"

#include "Core/ProfileMarkers.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <mutex>
#include <utility>

namespace DeimosForge::Core
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        constexpr const char* MainThreadName = "Main";
        constexpr const char* UnnamedThreadName = "Worker";

        struct ThreadScopes
        {
            std::string name = UnnamedThreadName;
            ProfileNode root;
            ProfileNode* open = nullptr;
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

            std::mutex nodeMutex;
            std::vector<ProfileNode> nodes;

            std::mutex frameMutex;
            uint64_t frameNumber = 0;
            std::deque<PendingFrame> frames;
        };

        ProfilerState& State()
        {
            static ProfilerState* state = new ProfilerState();
            return *state;
        }

        thread_local ThreadScopes s_thread;

        double Milliseconds(Clock::duration duration)
        {
            return std::chrono::duration<double, std::milli>(duration).count();
        }

        ProfileNode& FindOrAdd(std::vector<ProfileNode>& nodes, const char* name, const std::string& thread)
        {
            auto it = std::ranges::find_if(nodes, [&](const ProfileNode& node) { return node.name == name && node.thread == thread; });
            return it != nodes.end() ? *it : nodes.emplace_back(ProfileNode{ .name = name, .thread = thread });
        }

        void Merge(std::vector<ProfileNode>& nodes, const ProfileNode& added)
        {
            if (added.calls == 0)
            {
                return;
            }
            ProfileNode& node = FindOrAdd(nodes, added.name.c_str(), added.thread);
            node.totalMilliseconds += added.totalMilliseconds;
            node.ownMilliseconds += added.ownMilliseconds;
            node.calls += added.calls;
            for (const ProfileNode& child : added.children)
            {
                Merge(node.children, child);
            }
        }

        void PublishScopes()
        {
            std::lock_guard<std::mutex> lock(State().nodeMutex);
            for (const ProfileNode& node : s_thread.root.children)
            {
                Merge(State().nodes, node);
            }
            s_thread.root.children.clear();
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
            {
                std::lock_guard<std::mutex> lock(state.nodeMutex);
                nodes.swap(state.nodes);
            }
            SortLongestFirst(nodes);
            return nodes;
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
        s_thread.name = name;
    }

    ProfileNode* Profiler::GetOpenScope()
    {
        return IsRecording() ? s_thread.open : nullptr;
    }

    void Profiler::SetOpenScope(ProfileNode* scope)
    {
        s_thread.open = scope;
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
        m_parent = s_thread.open;
        m_node = &FindOrAdd((m_parent ? *m_parent : s_thread.root).children, marker.name, s_thread.name);
        s_thread.open = m_node;
        m_start = Clock::now();
    }

    void ProfileScope::End() const
    {
        double duration = Milliseconds(Clock::now() - m_start);
        m_node->totalMilliseconds += duration;
        m_node->ownMilliseconds += duration;
        ++m_node->calls;
        s_thread.open = m_parent;
        if (m_parent)
        {
            m_parent->ownMilliseconds -= duration;
            return;
        }
        PublishScopes();
    }

    ProfileRecorder::ProfileRecorder(Callback onFrame) : m_onFrame(std::move(onFrame))
    {
        ProfilerState& state = State();
        if (state.recorders.empty())
        {
            Profiler::NameThread(MainThreadName);
            TakeNodes(state);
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
