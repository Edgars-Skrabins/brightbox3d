#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace DeimosForge::Reflection
{
    class EngineObject;
}

namespace DeimosForge::Level
{
    class Level;

    using TimerHandle = uint64_t;

    class LevelTimers
    {
    public:
        explicit LevelTimers(const Level& level) : m_level(level) {}

        TimerHandle After(Reflection::EngineObject& owner, float seconds, std::function<void()> callback);
        TimerHandle Every(Reflection::EngineObject& owner, float seconds, std::function<void()> callback);
        void Cancel(TimerHandle handle);

        void Run();
        void RemoveDestroyed();
        void Clear() { m_timers.clear(); }
        size_t GetCount() const { return m_timers.size(); }

    private:
        struct Timer
        {
            TimerHandle handle;
            Reflection::EngineObject* owner;
            double dueTime;
            std::optional<double> interval;
            std::function<void()> callback;
        };

        TimerHandle Add(Reflection::EngineObject& owner, float seconds, std::optional<double> interval, std::function<void()> callback);
        std::vector<Timer>::iterator Find(TimerHandle handle);
        std::vector<TimerHandle> FindDue(double now) const;

        const Level& m_level;
        std::vector<Timer> m_timers;
        TimerHandle m_lastHandle = 0;
    };
}
