#pragma once

namespace DeimosForge::Runtime
{
    enum class FrameTiming
    {
        RealTime,
        Fixed
    };

    class FrameClock
    {
    public:
        static constexpr double MaxFrameDeltaTime = 0.1;
        static constexpr double MinimizedWaitTime = 0.1;
        static constexpr float AutomatedDeltaTime = 1.0f / 60.0f;

        explicit FrameClock(FrameTiming timing);

        float Tick();
        static void WaitWhileMinimized();

    private:
        FrameTiming m_timing;
        double m_previous = 0.0;
    };
}
