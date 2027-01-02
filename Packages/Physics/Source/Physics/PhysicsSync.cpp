#include "Level/Level.h"
#include "Physics/BodyShapes.h"
#include "Physics/JoltConversions.h"
#include "Physics/PhysicsWorldImplementation.h"
#include "Physics/ProfileMarkers.h"

#include <algorithm>
#include <vector>

namespace DeimosForge::Physics
{
    namespace
    {
        constexpr float ScaleChangeEpsilon = 1.0e-8f;

        size_t HierarchyDepth(const Level::LevelObject& object)
        {
            size_t depth = 0;
            for (const Level::LevelObject* parent = object.GetParent(); parent; parent = parent->GetParent())
            {
                ++depth;
            }
            return depth;
        }

        bool IsMoving(const JPH::BodyInterface& bodies, JPH::BodyID body, MotionType motion)
        {
            if (motion != MotionType::Kinematic)
            {
                return motion == MotionType::Dynamic && bodies.IsActive(body);
            }
            JPH::Vec3 linear;
            JPH::Vec3 angular;
            bodies.GetLinearAndAngularVelocity(body, linear, angular);
            return linear != JPH::Vec3::sZero() || angular != JPH::Vec3::sZero();
        }
    }

    void PhysicsWorld::Implementation::DetectChanges(Level::Level& level)
    {
        for (const auto& [id, record] : records)
        {
            Level::LevelObject* object = level.FindObject(id);
            if (!object)
            {
                continue;
            }
            const Level::LevelObject& owner = FindBodyOwner(*object);
            Math::Vector3 scale = SignedScale(object->GetTransform());
            if (owner.GetId() != record.owner || (scale - record.scale).LengthSquared() > ScaleChangeEpsilon || BoxRevision(*object) != record.boxRevision || !(OffsetFromBodyOwner(*object, owner) == record.offset))
            {
                dirty.insert({ id, owner.GetId(), record.owner });
            }
        }
    }

    void PhysicsWorld::Implementation::SyncBodies(Level::Level& level, float fixedDeltaTime)
    {
        Core::ProfileScope scope(ProfileMarkers::Sync);
        DetectChanges(level);
        RebuildDirtyBodies(level);
        SyncMovedBodies(level, fixedDeltaTime);
    }

    void PhysicsWorld::Implementation::SyncMovedBodies(Level::Level& level, float fixedDeltaTime)
    {
        JPH::BodyInterface& bodies = system->GetBodyInterface();
        for (auto& [id, record] : records)
        {
            Level::LevelObject* object = level.FindObject(id);
            if (!object)
            {
                continue;
            }
            const Level::Transform& transform = object->GetTransform();
            bool moved = transform.GetVersion() != record.transformVersion;
            JPH::RVec3 position = ToJoltPosition(transform.GetPosition());
            JPH::Quat rotation = ToJolt(transform.GetRotation());
            if (!record.solid.IsInvalid() && moved)
            {
                MoveBody(bodies, record.solid, position, rotation, record.motion, fixedDeltaTime);
            }
            if (!record.sensor.IsInvalid() && (moved || record.motion == MotionType::Dynamic))
            {
                MoveBody(bodies, record.sensor, position, rotation, MotionType::Kinematic, fixedDeltaTime);
            }
            record.transformVersion = transform.GetVersion();
        }
    }

    void PhysicsWorld::Implementation::MoveBody(JPH::BodyInterface& bodies, JPH::BodyID id, JPH::RVec3Arg position, JPH::QuatArg rotation, MotionType motion, float deltaTime)
    {
        if (motion == MotionType::Kinematic && deltaTime > 0.0f)
        {
            bodies.MoveKinematic(id, position, rotation, deltaTime);
            following.push_back(id);
        }
        else
        {
            WakeNeighbors(id);
            bodies.SetPositionAndRotation(id, position, rotation, JPH::EActivation::Activate);
            WakeNeighbors(id);
        }
    }

    void PhysicsWorld::Implementation::StopFollowingBodies()
    {
        JPH::BodyInterface& bodies = system->GetBodyInterface();
        for (JPH::BodyID body : following)
        {
            bodies.SetLinearAndAngularVelocity(body, JPH::Vec3::sZero(), JPH::Vec3::sZero());
        }
        following.clear();
    }

    void PhysicsWorld::Implementation::ReadBackBodies(Level::Level& level)
    {
        Core::ProfileScope scope(ProfileMarkers::Sync);
        struct MovedObject
        {
            size_t depth = 0;
            Level::LevelObject* object = nullptr;
            BodyRecord* record = nullptr;
        };

        JPH::BodyInterface& bodies = system->GetBodyInterface();
        std::vector<MovedObject> candidates;
        for (auto& [id, record] : records)
        {
            if (record.solid.IsInvalid() || record.motion == MotionType::Static)
            {
                continue;
            }
            if (Level::LevelObject* object = level.FindObject(id))
            {
                candidates.push_back({ HierarchyDepth(*object), object, &record });
            }
        }
        std::ranges::sort(candidates, {}, &MovedObject::depth);
        for (const MovedObject& candidate : candidates)
        {
            Level::Transform& transform = candidate.object->GetTransform();
            BodyRecord& record = *candidate.record;
            bool wasMovedByParent = record.motion == MotionType::Dynamic && transform.GetVersion() != record.transformVersion;
            if (!wasMovedByParent && !IsMoving(bodies, record.solid, record.motion))
            {
                continue;
            }
            JPH::RVec3 position;
            JPH::Quat rotation;
            bodies.GetPositionAndRotation(record.solid, position, rotation);
            transform.SetPositionAndRotation(FromJoltPosition(position), FromJolt(rotation));
            record.transformVersion = transform.GetVersion();
        }
    }
}
