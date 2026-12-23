#include "Rendering/SpriteAnimator.h"

#include "Level/LevelObject.h"
#include "Rendering/SpriteRenderer.h"

#include <algorithm>

namespace BrightBox3D::Rendering
{
    void SpriteAnimator::OnGameStart()
    {
        if (m_playOnStart && !m_isPlaying)
        {
            Play();
        }
    }

    void SpriteAnimator::Play()
    {
        m_time = 0.0f;
        m_isPlaying = m_animation.IsSet();
        ApplyFrame();
    }

    void SpriteAnimator::Play(const Assets::AssetReference<SpriteAnimation>& animation)
    {
        if (m_isPlaying && m_animation.guid == animation.guid)
        {
            return;
        }
        m_animation = animation;
        Play();
    }

    void SpriteAnimator::OnGameUpdate(float deltaTime)
    {
        if (m_isPlaying)
        {
            m_time += deltaTime * std::max(m_speed, 0.0f);
            ApplyFrame();
        }
    }

    void SpriteAnimator::ApplyFrame()
    {
        if (!m_isPlaying)
        {
            return;
        }
        Core::Result<std::shared_ptr<SpriteAnimation>> animation = m_animation.Load();
        if (!animation)
        {
            Assets::ReportLoadFailure(animation.GetError());
            m_isPlaying = false;
            return;
        }
        SpriteAnimationSample sample = (*animation)->Sample(m_time);
        if (SpriteRenderer* renderer = GetOwner()->GetComponent<SpriteRenderer>(); renderer && !(*animation)->m_frames.empty())
        {
            if ((*animation)->m_sheet.IsSet())
            {
                renderer->SetSheet((*animation)->m_sheet);
            }
            renderer->SetFrame(sample.frame);
        }
        if (sample.isFinished)
        {
            m_isPlaying = false;
            OnFinished.Broadcast();
        }
    }
}
