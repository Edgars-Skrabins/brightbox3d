#include "PlatformerHero.h"

#include "Core/Debug.h"
#include "Framework/PlayerController.h"
#include "Physics/PhysicsWorld.h"
#include "Physics/Rigidbody.h"
#include "Platform/Key.h"
#include "Rendering/SpriteAnimator.h"
#include "Rendering/SpriteRenderer.h"

using namespace BrightBox3D;
using BrightBox3D::Platform::Key;

namespace
{
    constexpr float HalfHeight = 0.5f;
    constexpr float FootWidth = 0.25f;
    constexpr float GroundProbe = 0.1f;
}

void PlatformerHero::OnGameStart()
{
    Debug::Log("Hero spawned");
}

bool PlatformerHero::IsOnGround() const
{
    Math::Vector3 position = GetTransform().GetPosition();
    for (float side : { -FootWidth, FootWidth })
    {
        Physics::RaycastHit hit;
        Math::Vector3 origin = position + Math::Vector3(side, -HalfHeight - 0.01f, 0.0f);
        if (Physics::PhysicsWorld::Raycast(GetLevel(), origin, { 0.0f, -1.0f, 0.0f }, GroundProbe, hit) && hit.object != this)
        {
            return true;
        }
    }
    return false;
}

void PlatformerHero::OnGameUpdate(float)
{
    Framework::PlayerController* controller = GetController();
    auto* body = GetComponent<Physics::Rigidbody>();
    if (!controller || !body)
    {
        return;
    }
    float direction = (controller->IsKeyDown(Key::D) ? 1.0f : 0.0f) - (controller->IsKeyDown(Key::A) ? 1.0f : 0.0f);
    bool isOnGround = IsOnGround();
    if (isOnGround && !m_wasOnGround)
    {
        Debug::Log("Hero landed");
    }
    m_wasOnGround = isOnGround;
    Math::Vector3 velocity = body->GetLinearVelocity();
    velocity.x = direction * m_moveSpeed;
    if (isOnGround && controller->IsKeyDown(Key::Space))
    {
        velocity.y = m_jumpSpeed;
    }
    body->SetLinearVelocity(velocity);
    if (auto* sprite = GetComponent<Rendering::SpriteRenderer>(); sprite && direction != 0.0f)
    {
        sprite->SetFlipX(direction < 0.0f);
    }
    if (auto* animator = GetComponent<Rendering::SpriteAnimator>())
    {
        animator->Play(direction != 0.0f ? m_run : m_idle);
    }
}
