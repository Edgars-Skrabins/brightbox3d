#include "Physics/BodyShapes.h"

#include "Geometry/BoxSource.h"
#include "Level/LevelObject.h"
#include "Physics/Collider.h"
#include "Physics/ColliderShapes.h"

#include <cmath>

namespace DeimosForge::Physics
{
    namespace
    {
        void AddSolids(const Level::LevelObject& object, const Math::Matrix4& offset, MotionType motion, ShapeList& solids)
        {
            for (const Collider* collider : object.GetComponents<Collider>())
            {
                if (!collider->IsEnabled() || collider->IsTrigger())
                {
                    continue;
                }
                if (JPH::RefConst<JPH::Shape> shape = CreateColliderShape(*collider, motion))
                {
                    solids.push_back(ApplyOffset(shape, offset));
                }
            }
        }

        void AddJoinedSolids(const Level::LevelObject& parent, const Math::Matrix4& parentOffset, MotionType motion, ShapeList& solids)
        {
            for (const Level::LevelObject* child : parent.GetChildren())
            {
                if (child->IsPendingDestroy() || !child->IsActiveInHierarchy() || EnabledRigidbody(*child))
                {
                    continue;
                }
                Math::Matrix4 offset = child->GetTransform().GetLocalMatrix() * parentOffset;
                AddSolids(*child, offset, motion, solids);
                AddJoinedSolids(*child, offset, motion, solids);
            }
        }
    }

    const Rigidbody* EnabledRigidbody(const Level::LevelObject& object)
    {
        const Rigidbody* rigidbody = object.GetComponent<Rigidbody>();
        return rigidbody && rigidbody->IsEnabled() ? rigidbody : nullptr;
    }

    const Level::LevelObject& FindBodyOwner(const Level::LevelObject& object)
    {
        for (const Level::LevelObject* candidate = &object; candidate; candidate = candidate->GetParent())
        {
            if (EnabledRigidbody(*candidate))
            {
                return *candidate;
            }
        }
        return object;
    }

    Math::Matrix4 OffsetFromBodyOwner(const Level::LevelObject& object, const Level::LevelObject& owner)
    {
        Math::Matrix4 offset;
        for (const Level::LevelObject* current = &object; current != &owner; current = current->GetParent())
        {
            offset = offset * current->GetTransform().GetLocalMatrix();
        }
        return offset;
    }

    Math::Vector3 SignedScale(const Level::Transform& transform)
    {
        const Math::Matrix4& world = transform.GetWorldMatrix();
        Math::Vector3 scale = transform.GetLossyScale();
        scale.x = std::copysign(scale.x, Math::Vector3::Dot(world.GetRight(), transform.GetRight()));
        scale.y = std::copysign(scale.y, Math::Vector3::Dot(world.GetUp(), transform.GetUp()));
        scale.z = std::copysign(scale.z, Math::Vector3::Dot(world.GetForward(), transform.GetForward()));
        return scale;
    }

    uint64_t BoxRevision(const Level::LevelObject& object)
    {
        for (const Collider* collider : object.GetComponents<Collider>())
        {
            if (const Geometry::BoxSource* source = collider->ResolveBoxes())
            {
                return source->GetBoxRevision();
            }
        }
        return 0;
    }

    ShapeList CollectSolids(const Level::LevelObject& owner, MotionType motion)
    {
        ShapeList solids;
        Math::Matrix4 scale = Math::Matrix4::Scale(SignedScale(owner.GetTransform()));
        AddSolids(owner, scale, motion, solids);
        if (EnabledRigidbody(owner))
        {
            AddJoinedSolids(owner, scale, motion, solids);
        }
        return solids;
    }

    ShapeList CollectSensors(const Level::LevelObject& object)
    {
        ShapeList sensors;
        for (const Collider* collider : object.GetComponents<Collider>())
        {
            if (!collider->IsEnabled() || !collider->IsTrigger())
            {
                continue;
            }
            if (JPH::RefConst<JPH::Shape> shape = CreateColliderShape(*collider, MotionType::Static))
            {
                sensors.push_back(ApplyScale(shape, SignedScale(object.GetTransform())));
            }
        }
        return sensors;
    }
}
