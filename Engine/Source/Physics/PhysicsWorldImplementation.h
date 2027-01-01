#pragma once

#include "Core/Guid.h"
#include "Math/Matrix4.h"
#include "Math/Vector3.h"
#include "Physics/PhysicsContacts.h"
#include "Physics/PhysicsWorld.h"
#include "Physics/Rigidbody.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace DeimosForge::Physics
{
    using ContactPoint = std::pair<uint32_t, uint32_t>;
    using TouchKey = std::tuple<Core::Guid, Core::Guid, bool>;

    struct Touch
    {
        Core::Guid first;
        Core::Guid second;
        bool isTrigger = false;
        bool isReported = false;
        ContactEvent event;
        std::set<std::pair<ContactPoint, ContactPoint>> contacts;
        std::set<std::pair<ContactPoint, ContactPoint>> sleepingContacts;
    };

    constexpr Math::Vector3 DefaultGravity{ 0.0f, -9.81f, 0.0f };

    struct PhysicsWorld::Implementation
    {
        struct BodyRecord
        {
            JPH::BodyID solid;
            JPH::BodyID sensor;
            Core::Guid owner;
            Math::Matrix4 offset;
            uint64_t transformVersion = 0;
            uint64_t boxRevision = 0;
            Math::Vector3 scale{ 1.0f, 1.0f, 1.0f };
            MotionType motion = MotionType::Static;
        };

        std::unique_ptr<JPH::PhysicsSystem> system;
        ContactRecorder contacts;
        std::unordered_map<Core::Guid, BodyRecord> records;
        std::unordered_map<uint32_t, Core::Guid> owners;
        std::unordered_set<Core::Guid> dirty;
        std::vector<JPH::BodyID> following;
        std::map<TouchKey, Touch> touches;
        Math::Vector3 gravity = DefaultGravity;

        void WakeNeighbors(JPH::BodyID body);
        void DestroyBodies(const BodyRecord& record);
        void RebuildDirtyBodies(Level::Level& level);
        void RebuildBodies(Level::Level& level, const Core::Guid& id);
        JPH::BodyID CreateBodies(Level::LevelObject& object);

        void SyncBodies(Level::Level& level, float fixedDeltaTime);
        void DetectChanges(Level::Level& level);
        void SyncMovedBodies(Level::Level& level, float fixedDeltaTime);
        void MoveBody(JPH::BodyInterface& bodies, JPH::BodyID id, JPH::RVec3Arg position, JPH::QuatArg rotation, MotionType motion, float deltaTime);
        void StopFollowingBodies();
        void ReadBackBodies(Level::Level& level);

        void RecordContact(const ContactEvent& event);
        bool IsAwake(const std::pair<ContactPoint, ContactPoint>& contact) const;
        void DropContacts(JPH::BodyID body);
        void ReleaseWokenContacts();
        void DispatchContacts(Level::Level& level);
        void EndTouchesOfDestroyedObjects(Level::Level& level);

        JPH::BodyInterface* BodiesFor(const Rigidbody& rigidbody);
    };
}
