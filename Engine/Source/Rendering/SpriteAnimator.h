#pragma once

#include "Core/Event.h"
#include "Level/LevelObjectComponent.h"
#include "Rendering/SpriteAnimation.h"

namespace BrightBox3D::Rendering
{
    BrightClass(.category = Categories::Sprite, .icon = Icon::Film)
    class SpriteAnimator : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnGameStart() override;
        void OnGameUpdate(float deltaTime) override;

        void Play();
        void Play(const Assets::AssetReference<SpriteAnimation>& animation);
        void Stop() { m_isPlaying = false; }
        bool IsPlaying() const { return m_isPlaying; }
        const Assets::AssetReference<SpriteAnimation>& GetAnimation() const { return m_animation; }
        float GetSpeed() const { return m_speed; }
        void SetSpeed(float speed) { m_speed = speed; }

        Core::Event<> OnFinished;

    private:
        void ApplyFrame();

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        Assets::AssetReference<SpriteAnimation> m_animation;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        float m_speed = 1.0f;

        BrightProperty(.edit = Edit::Anywhere, .category = Categories::Animation)
        bool m_playOnStart = true;

        float m_time = 0.0f;
        bool m_isPlaying = false;
    };
}
