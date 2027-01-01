#include "Runtime/FrameClock.h"

#include "Platform/Window.h"

#include <algorithm>

namespace DeimosForge::Runtime
{
    FrameClock::FrameClock(FrameTiming timing) : m_timing(timing), m_previous(Platform::Window::GetTime())
    {
    }

    float FrameClock::Tick()
    {
        if (m_timing == FrameTiming::Fixed)
        {
            return AutomatedDeltaTime;
        }
        double now = Platform::Window::GetTime();
        double deltaTime = std::min(now - m_previous, MaxFrameDeltaTime);
        m_previous = now;
        return static_cast<float>(deltaTime);
    }

    void FrameClock::WaitWhileMinimized()
    {
        Platform::Window::WaitEvents(MinimizedWaitTime);
    }
}
