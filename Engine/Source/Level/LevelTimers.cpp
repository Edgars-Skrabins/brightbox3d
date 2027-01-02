#include "Level/LevelTimers.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Level/Level.h"
#include "Reflection/GameCall.h"
#include "Reflection/TypeRegistry.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace DeimosForge::Level
{
    namespace
    {
        bool IsDestroyed(const Reflection::EngineObject& object)
        {
            const auto* component = Reflection::Cast<LevelObjectComponent>(&object);
            return object.IsPendingDestroy() || (component && (!component->GetOwner() || component->GetOwner()->IsPendingDestroy()));
        }

        double NextDueTime(double dueTime, double interval, double now)
        {
            return interval > 0.0 ? dueTime + interval * (std::floor((now - dueTime) / interval) + 1.0) : now;
        }

        void DropAllTimers()
        {
            size_t count = 0;
            for (Level* level : Level::GetAllLevels())
            {
                count += level->GetTimers().GetCount();
                level->GetTimers().Clear();
            }
            if (count > 0)
            {
                Core::Log::Warning(Core::Text(Core::EngineText::TimersDropped, count));
            }
        }

        const Core::EventHandle s_moduleUnloading = Reflection::TypeRegistry::OnModuleUnloading().Subscribe([](const std::string&) { DropAllTimers(); });
    }

    TimerHandle LevelTimers::After(Reflection::EngineObject& owner, float seconds, std::function<void()> callback)
    {
        return Add(owner, seconds, std::nullopt, std::move(callback));
    }

    TimerHandle LevelTimers::Every(Reflection::EngineObject& owner, float seconds, std::function<void()> callback)
    {
        return Add(owner, seconds, seconds, std::move(callback));
    }

    TimerHandle LevelTimers::Add(Reflection::EngineObject& owner, float seconds, std::optional<double> interval, std::function<void()> callback)
    {
        if (!m_level.IsPlaying())
        {
            Core::Log::Warning(Core::Text(Core::EngineText::TimerWithoutGame));
            return 0;
        }
        if (IsDestroyed(owner))
        {
            return 0;
        }
        m_timers.push_back({ ++m_lastHandle, &owner, static_cast<double>(m_level.GetTime()) + seconds, interval, std::move(callback) });
        return m_lastHandle;
    }

    void LevelTimers::Cancel(TimerHandle handle)
    {
        std::erase_if(m_timers, [&](const Timer& timer) { return timer.handle == handle; });
    }

    void LevelTimers::RemoveDestroyed()
    {
        std::erase_if(m_timers, [](const Timer& timer) { return IsDestroyed(*timer.owner); });
    }

    std::vector<LevelTimers::Timer>::iterator LevelTimers::Find(TimerHandle handle)
    {
        return std::ranges::find(m_timers, handle, &Timer::handle);
    }

    std::vector<TimerHandle> LevelTimers::FindDue(double now) const
    {
        std::vector<const Timer*> due;
        for (const Timer& timer : m_timers)
        {
            if (timer.dueTime <= now)
            {
                due.push_back(&timer);
            }
        }
        std::ranges::stable_sort(due, {}, &Timer::dueTime);
        std::vector<TimerHandle> handles;
        std::ranges::transform(due, std::back_inserter(handles), &Timer::handle);
        return handles;
    }

    void LevelTimers::Run()
    {
        double now = m_level.GetTime();
        for (TimerHandle handle : FindDue(now))
        {
            auto timer = Find(handle);
            if (timer == m_timers.end())
            {
                continue;
            }
            Reflection::EngineObject& owner = *timer->owner;
            if (owner.HasFailed() || IsDestroyed(owner))
            {
                m_timers.erase(timer);
                continue;
            }
            std::function<void()> callback = std::move(timer->callback);
            if (timer->interval)
            {
                timer->dueTime = NextDueTime(timer->dueTime, *timer->interval, now);
            }
            else
            {
                m_timers.erase(timer);
            }
            Reflection::GameCall::Invoke(owner, Reflection::GameCallback::Timer, callback);
            if (auto repeated = Find(handle); repeated != m_timers.end())
            {
                repeated->callback = std::move(callback);
            }
        }
    }
}
