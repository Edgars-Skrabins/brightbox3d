#pragma once

#include "Rendering/SpriteSheet.h"

#include <cstdint>
#include <vector>

namespace DeimosForge::Rendering
{
    DeimosEnum()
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

    DeimosClass()
    class SpriteAnimation : public Assets::Asset
    {
        DeimosBody()
    public:
        static constexpr Assets::AssetType Type = Assets::AssetType::SpriteAnimation;

        SpriteAnimationSample Sample(float time) const;
        float GetLength() const;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        Assets::AssetReference<SpriteSheet> m_sheet;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        SpritePlayback m_playback = SpritePlayback::Loop;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        float m_framesPerSecond = 12.0f;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        std::vector<int32_t> m_frames;

        DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        std::vector<float> m_durations;

    private:
        float GetDuration(size_t index) const;
        size_t GetStepCount() const;
        size_t GetStepIndex(size_t step) const;
    };
}
