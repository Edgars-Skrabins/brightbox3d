#include "PlatformerPatrol.h"

#include "Level/LevelObject.h"
#include "Rendering/SpriteRenderer.h"

void PlatformerPatrol::OnGameStart()
{
    m_start = GetTransform().GetPosition().x;
}

void PlatformerPatrol::OnGameUpdate(float deltaTime)
{
    DeimosForge::Math::Vector3 position = GetTransform().GetPosition();
    position.x += m_direction * m_speed * deltaTime;
    if (position.x > m_start + m_distance || position.x < m_start)
    {
        m_direction = position.x < m_start ? 1.0f : -1.0f;
    }
    GetTransform().SetPosition(position);
    if (auto* sprite = GetOwner()->GetComponent<DeimosForge::Rendering::SpriteRenderer>())
    {
        sprite->SetFlipX(m_direction < 0.0f);
    }
}
