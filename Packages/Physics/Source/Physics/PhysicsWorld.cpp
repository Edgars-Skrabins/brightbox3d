#include "Physics/PhysicsWorld.h"

#include "Level/Level.h"
#include "Physics/BodyShapes.h"
#include "Physics/Collider.h"
#include "Physics/ColliderShapes.h"
#include "Physics/JoltConversions.h"
#include "Physics/JoltRuntime.h"
#include "Physics/PhysicsWorldImplementation.h"
#include "Physics/Rigidbody.h"

namespace DeimosForge::Physics
{
    static_assert(Rigidbody::InvalidBodyId == JPH::BodyID::cInvalidBodyID);

    namespace
    {
        bool IsPhysicsComponent(const Level::LevelObjectComponent& component)
        {
            return component.IsA<Collider>() || component.IsA<Rigidbody>();
        }

        bool HasPhysicsComponent(Level::LevelObject& object)
        {
            return object.GetComponent<Collider>() || object.GetComponent<Rigidbody>();
        }
    }

    PhysicsWorld::PhysicsWorld(Level::Level& level) : LevelSubsystem(level), m_implementation(std::make_unique<Implementation>())
    {
    }

    PhysicsWorld::~PhysicsWorld()
    {
        OnGameEnd();
    }

    PhysicsWorld* PhysicsWorld::Get(const Level::Level* level)
    {
        return level ? level->GetSubsystem<PhysicsWorld>() : nullptr;
    }

    bool PhysicsWorld::IsRunning() const
    {
        return m_implementation->system != nullptr;
    }

    void PhysicsWorld::OnGameStart()
    {
        std::unique_ptr<JPH::PhysicsSystem> system = JoltRuntime::Get().CreateSystem();
        system->SetGravity(ToJolt(m_implementation->gravity));
        system->SetContactListener(&m_implementation->contacts);
        system->SetCombineFriction(CombineFriction);
        system->SetCombineRestitution(CombineRestitution);
        m_implementation->system = std::move(system);
        GetLevel()->ForEachObject([&](Level::LevelObject& object)
        {
            if (HasPhysicsComponent(object))
            {
                m_implementation->dirty.insert(object.GetId());
            }
        });
        m_implementation->SyncBodies(*GetLevel(), 0.0f);
        m_implementation->system->OptimizeBroadPhase();
    }

    void PhysicsWorld::OnGameEnd()
    {
        if (!m_implementation->system)
        {
            return;
        }
        m_implementation->records.clear();
        m_implementation->owners.clear();
        m_implementation->dirty.clear();
        m_implementation->following.clear();
        m_implementation->touches.clear();
        m_implementation->system.reset();
    }

    void PhysicsWorld::OnPreFixedUpdate(float fixedDeltaTime)
    {
        if (m_implementation->system)
        {
            m_implementation->SyncBodies(*GetLevel(), fixedDeltaTime);
        }
    }

    void PhysicsWorld::OnGameUpdateFixed(float fixedDeltaTime)
    {
        if (!m_implementation->system || fixedDeltaTime <= 0.0f)
        {
            return;
        }
        m_implementation->SyncBodies(*GetLevel(), fixedDeltaTime);
        m_implementation->ReleaseWokenContacts();
        JoltRuntime::Get().Update(*m_implementation->system, fixedDeltaTime);
        m_implementation->StopFollowingBodies();
        m_implementation->ReadBackBodies(*GetLevel());
        m_implementation->DispatchContacts(*GetLevel());
    }

    void PhysicsWorld::OnGameUpdateLate(float deltaTime)
    {
        m_implementation->EndTouchesOfDestroyedObjects(*GetLevel());
    }

    void PhysicsWorld::MarkDirty(Level::LevelObject& object)
    {
        m_implementation->dirty.insert({ object.GetId(), FindBodyOwner(object).GetId() });
    }

    void PhysicsWorld::OnComponentAdded(Level::LevelObjectComponent& component)
    {
        if (IsPhysicsComponent(component))
        {
            MarkDirty(*component.GetOwner());
        }
    }

    void PhysicsWorld::OnComponentRemoved(Level::LevelObjectComponent& component)
    {
        if (!IsPhysicsComponent(component))
        {
            return;
        }
        Level::LevelObject& owner = *component.GetOwner();
        MarkDirty(owner);
        if (auto* rigidbody = Reflection::Cast<Rigidbody>(&component))
        {
            rigidbody->SetBodyId(Rigidbody::InvalidBodyId);
        }
        auto it = m_implementation->records.find(owner.GetId());
        if (owner.IsPendingDestroy() && it != m_implementation->records.end() && m_implementation->system)
        {
            m_implementation->DestroyBodies(it->second);
            m_implementation->records.erase(it);
        }
    }

    void PhysicsWorld::SetGravity(const Math::Vector3& gravity)
    {
        m_implementation->gravity = gravity;
        if (m_implementation->system)
        {
            m_implementation->system->SetGravity(ToJolt(gravity));
        }
    }

    Math::Vector3 PhysicsWorld::GetGravity() const
    {
        return m_implementation->gravity;
    }

    namespace
    {
        struct Registration
        {
            Registration()
            {
                Level::LevelSubsystemRegistry::Register<PhysicsWorld>();
            }
        };

        Registration s_registration;
    }
}
