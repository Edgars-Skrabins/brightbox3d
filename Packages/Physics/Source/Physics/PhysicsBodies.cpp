#include "Level/Level.h"
#include "Physics/BodyShapes.h"
#include "Physics/Collider.h"
#include "Physics/ColliderShapes.h"
#include "Physics/JoltConversions.h"
#include "Physics/JoltRuntime.h"
#include "Physics/PhysicsWorldImplementation.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>

#include <algorithm>

namespace DeimosForge::Physics
{
    namespace
    {
        constexpr float MinimumMass = 0.001f;
        constexpr float WakeMargin = 0.05f;

        enum class BodyContact
        {
            Solid,
            Intangible
        };

        struct BodyMotion
        {
            JPH::Vec3 linearVelocity = JPH::Vec3::sZero();
            JPH::Vec3 angularVelocity = JPH::Vec3::sZero();
            JPH::Vec3 force = JPH::Vec3::sZero();
            JPH::Vec3 torque = JPH::Vec3::sZero();
        };

        BodyMotion ReadMotion(const JPH::PhysicsSystem& system, JPH::BodyID id)
        {
            BodyMotion motion;
            JPH::BodyLockRead lock(system.GetBodyLockInterface(), id);
            if (lock.Succeeded() && !lock.GetBody().IsStatic())
            {
                const JPH::Body& body = lock.GetBody();
                motion.linearVelocity = body.GetLinearVelocity();
                motion.angularVelocity = body.GetAngularVelocity();
                if (body.IsDynamic())
                {
                    motion.force = body.GetAccumulatedForce();
                    motion.torque = body.GetAccumulatedTorque();
                }
            }
            return motion;
        }

        void ApplyMotion(JPH::BodyInterface& bodies, JPH::BodyID id, const BodyMotion& motion)
        {
            bodies.SetLinearAndAngularVelocity(id, motion.linearVelocity, motion.angularVelocity);
            bodies.AddForceAndTorque(id, motion.force, motion.torque);
        }

        JPH::EMotionType ToJoltMotionType(MotionType motion)
        {
            switch (motion)
            {
            case MotionType::Dynamic:
                return JPH::EMotionType::Dynamic;
            case MotionType::Kinematic:
                return JPH::EMotionType::Kinematic;
            case MotionType::Static:
                return JPH::EMotionType::Static;
            }
            return JPH::EMotionType::Static;
        }

        JPH::EAllowedDOFs AllowedMotion(const Rigidbody& rigidbody)
        {
            constexpr JPH::EAllowedDOFs PlaneTranslation = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY;
            bool isPlanar = rigidbody.GetMotionPlane() == MotionPlane::XY;
            if (rigidbody.GetFreezeRotation())
            {
                return isPlanar ? PlaneTranslation : PlaneTranslation | JPH::EAllowedDOFs::TranslationZ;
            }
            return isPlanar ? JPH::EAllowedDOFs::Plane2D : JPH::EAllowedDOFs::All;
        }

        void ApplyRigidbodySettings(JPH::BodyCreationSettings& settings, const Rigidbody& rigidbody)
        {
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
            settings.mMassPropertiesOverride.mMass = std::max(rigidbody.GetMass(), MinimumMass);
            settings.mGravityFactor = rigidbody.GetGravityScale();
            settings.mLinearDamping = rigidbody.GetLinearDamping();
            settings.mAngularDamping = rigidbody.GetAngularDamping();
            settings.mMotionQuality = rigidbody.GetContinuousCollision() ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;
            settings.mAllowedDOFs = AllowedMotion(rigidbody);
        }

        JPH::BodyID CreateSolidBody(JPH::BodyInterface& bodies, const ShapeList& solids, const Level::Transform& transform, MotionType motion, const Rigidbody* rigidbody, BodyContact contact)
        {
            JPH::RefConst<JPH::Shape> shape = CombineShapes(solids);
            JPH::BodyCreationSettings settings(shape, ToJoltPosition(transform.GetPosition()), ToJolt(transform.GetRotation()), ToJoltMotionType(motion), motion == MotionType::Static ? StaticLayer : MovingLayer);
            if (rigidbody)
            {
                ApplyRigidbodySettings(settings, *rigidbody);
            }
            if (contact == BodyContact::Intangible)
            {
                settings.mObjectLayer = IntangibleLayer;
                settings.mIsSensor = true;
            }
            return bodies.CreateAndAddBody(settings, JPH::EActivation::Activate);
        }

        JPH::BodyID CreateSensorBody(JPH::BodyInterface& bodies, const ShapeList& sensors, const Level::Transform& transform)
        {
            JPH::RefConst<JPH::Shape> shape = CombineShapes(sensors);
            JPH::BodyCreationSettings settings(shape, ToJoltPosition(transform.GetPosition()), ToJolt(transform.GetRotation()), JPH::EMotionType::Kinematic, MovingLayer);
            settings.mIsSensor = true;
            settings.mCollideKinematicVsNonDynamic = true;
            return bodies.CreateAndAddBody(settings, JPH::EActivation::Activate);
        }
    }

    void PhysicsWorld::Implementation::WakeNeighbors(JPH::BodyID body)
    {
        JPH::BodyInterface& bodies = system->GetBodyInterface();
        JPH::AABox bounds = bodies.GetTransformedShape(body).GetWorldSpaceBounds();
        bounds.ExpandBy(JPH::Vec3::sReplicate(WakeMargin));
        bodies.ActivateBodiesInAABox(bounds, {}, {});
    }

    void PhysicsWorld::Implementation::DestroyBodies(const BodyRecord& record)
    {
        JPH::BodyInterface& bodies = system->GetBodyInterface();
        if (!record.solid.IsInvalid())
        {
            WakeNeighbors(record.solid);
        }
        for (JPH::BodyID body : { record.solid, record.sensor })
        {
            if (!body.IsInvalid())
            {
                DropContacts(body);
                owners.erase(body.GetIndexAndSequenceNumber());
                bodies.RemoveBody(body);
                bodies.DestroyBody(body);
            }
        }
    }

    void PhysicsWorld::Implementation::RebuildDirtyBodies(Level::Level& level)
    {
        std::unordered_set<Core::Guid> rebuild;
        rebuild.swap(dirty);
        for (const Core::Guid& id : rebuild)
        {
            RebuildBodies(level, id);
        }
    }

    void PhysicsWorld::Implementation::RebuildBodies(Level::Level& level, const Core::Guid& id)
    {
        BodyMotion motion;
        auto existing = records.find(id);
        if (existing != records.end())
        {
            if (std::erase(following, existing->second.solid) == 0)
            {
                motion = ReadMotion(*system, existing->second.solid);
            }
            DestroyBodies(existing->second);
            records.erase(existing);
        }
        Level::LevelObject* object = level.FindObject(id);
        if (!object)
        {
            return;
        }
        if (Rigidbody* rigidbody = object->GetComponent<Rigidbody>())
        {
            rigidbody->SetBodyId(Rigidbody::InvalidBodyId);
        }
        if (!object->IsPendingDestroy() && object->IsActiveInHierarchy())
        {
            JPH::BodyID solid = CreateBodies(*object);
            ApplyMotion(system->GetBodyInterface(), solid, motion);
        }
    }

    JPH::BodyID PhysicsWorld::Implementation::CreateBodies(Level::LevelObject& object)
    {
        const Level::LevelObject& owner = FindBodyOwner(object);
        const Rigidbody* rigidbody = EnabledRigidbody(object);
        if (!rigidbody && !object.GetComponent<Collider>())
        {
            return {};
        }

        JPH::BodyInterface& bodies = system->GetBodyInterface();
        const Level::Transform& transform = object.GetTransform();
        BodyRecord record;
        record.motion = rigidbody ? rigidbody->GetMotionType() : MotionType::Static;
        record.owner = owner.GetId();
        record.offset = OffsetFromBodyOwner(object, owner);
        record.scale = SignedScale(transform);
        record.boxRevision = BoxRevision(object);
        record.transformVersion = transform.GetVersion();
        ShapeList solids = &owner == &object ? CollectSolids(object, record.motion) : ShapeList();
        ShapeList sensors = CollectSensors(object);
        BodyContact contact = BodyContact::Solid;
        if (solids.empty() && record.motion == MotionType::Dynamic)
        {
            contact = sensors.empty() ? BodyContact::Solid : BodyContact::Intangible;
            solids.push_back(CreateFallbackShape());
        }
        if (!solids.empty())
        {
            record.solid = CreateSolidBody(bodies, solids, transform, record.motion, rigidbody, contact);
            WakeNeighbors(record.solid);
        }
        if (!sensors.empty())
        {
            record.sensor = CreateSensorBody(bodies, sensors, transform);
        }
        for (JPH::BodyID body : { record.solid, record.sensor })
        {
            if (!body.IsInvalid())
            {
                owners[body.GetIndexAndSequenceNumber()] = object.GetId();
            }
        }
        if (rigidbody)
        {
            object.GetComponent<Rigidbody>()->SetBodyId(record.solid.GetIndexAndSequenceNumber());
        }
        records[object.GetId()] = record;
        return record.solid;
    }
}
