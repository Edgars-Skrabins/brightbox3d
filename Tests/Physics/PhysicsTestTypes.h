#pragma once

#include "Level/LevelObject.h"
#include "Physics/CollisionInfo.h"
#include "Physics/Rigidbody.h"

#include <gtest/gtest.h>

namespace DeimosForge::Tests
{
    BrightClass()
    class CollisionRecorder : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnCollisionEnter(const Physics::CollisionInfo& collision) override { ++collisionEnter; }
        void OnCollisionExit(const Physics::CollisionInfo& collision) override { ++collisionExit; lastExited = collision.other; }
        void OnTriggerEnter(const Physics::CollisionInfo& collision) override { ++triggerEnter; lastOther = collision.other; }
        void OnTriggerExit(const Physics::CollisionInfo& collision) override { ++triggerExit; }

        int collisionEnter = 0;
        int collisionExit = 0;
        int triggerEnter = 0;
        int triggerExit = 0;
        Level::LevelObject* lastOther = nullptr;
        Level::LevelObject* lastExited = nullptr;
    };

    BrightClass()
    class TeleportsOnce : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        static constexpr float Distance = 25.0f;

        void OnGameUpdateFixed(float fixedDeltaTime) override
        {
            if (!m_hasMoved)
            {
                m_hasMoved = true;
                GetOwner()->GetTransform().SetPosition({ Distance, 0.0f, 0.0f });
            }
        }

    private:
        bool m_hasMoved = false;
    };

    BrightClass()
    class ChangesMassEveryStep : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        void OnGameUpdateFixed(float fixedDeltaTime) override
        {
            m_mass += 1.0f;
            GetOwner()->GetComponent<Physics::Rigidbody>()->SetMass(m_mass);
        }

    private:
        float m_mass = 1.0f;
    };

    BrightClass()
    class AddsComponentsOnCollision : public Level::LevelObjectComponent
    {
        BrightBody()
    public:
        static constexpr int AddedCount = 16;

        void OnCollisionEnter(const Physics::CollisionInfo& collision) override
        {
            for (int i = 0; i < AddedCount; ++i)
            {
                EXPECT_TRUE(GetOwner()->AddComponent<CollisionRecorder>());
            }
        }
    };
}
