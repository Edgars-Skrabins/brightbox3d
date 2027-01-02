#include "Rendering/SpriteAnimation.h"

#include <algorithm>
#include <cmath>

namespace DeimosForge::Rendering
{
    namespace
    {
        constexpr float MinimumFramesPerSecond = 0.01f;
    }

    float SpriteAnimation::GetDuration(size_t index) const
    {
        if (index < m_durations.size() && m_durations[index] > 0.0f)
        {
            return m_durations[index];
        }
        return 1.0f / std::max(m_framesPerSecond, MinimumFramesPerSecond);
    }

    size_t SpriteAnimation::GetStepCount() const
    {
        bool returns = m_playback == SpritePlayback::PingPong && m_frames.size() > 2;
        return returns ? m_frames.size() * 2 - 2 : m_frames.size();
    }

    size_t SpriteAnimation::GetStepIndex(size_t step) const
    {
        return step < m_frames.size() ? step : m_frames.size() * 2 - 2 - step;
    }

    float SpriteAnimation::GetLength() const
    {
        float length = 0.0f;
        for (size_t step = 0; step < GetStepCount(); ++step)
        {
            length += GetDuration(GetStepIndex(step));
        }
        return length;
    }

    SpriteAnimationSample SpriteAnimation::Sample(float time) const
    {
        if (m_frames.empty())
        {
            return { 0, true };
        }
        float length = GetLength();
        if (m_playback == SpritePlayback::Once && time >= length)
        {
            return { m_frames.back(), true };
        }
        float remaining = std::fmod(std::max(time, 0.0f), length);
        for (size_t step = 0; step < GetStepCount(); ++step)
        {
            size_t index = GetStepIndex(step);
            remaining -= GetDuration(index);
            if (remaining < 0.0f)
            {
                return { m_frames[index], false };
            }
        }
        return { m_frames[GetStepIndex(GetStepCount() - 1)], false };
    }
}
