#pragma once

#include "Rendering/SpriteSheet.h"

#include <cstdint>
#include <vector>

namespace BrightBox3D::Rendering
{
    BrightEnum()
    enum class SpritePlayback
    {
        Loop,
        Once,
        PingPong
    };

    struct SpriteAnimationSample
    {
        int32_t frame = 0;
        bool isFinished = false;
    };

    BrightClass()
    class SpriteAnimation : public Assets::Asset
    {
        BrightBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::SpriteAnimation;

        SpriteAnimationSample Sample(float time) const;
        float GetLength() const;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        Assets::AssetReference<SpriteSheet> m_sheet;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        SpritePlayback m_playback = SpritePlayback::Loop;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        float m_framesPerSecond = 12.0f;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        std::vector<int32_t> m_frames;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        std::vector<float> m_durations;

    private:
        float GetDuration(size_t index) const;
        size_t GetStepCount() const;
        size_t GetStepIndex(size_t step) const;
    };
}
