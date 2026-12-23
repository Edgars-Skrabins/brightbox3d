#include "Physics/PhysicsContacts.h"

#include "Level/Level.h"
#include "Physics/CollisionInfo.h"
#include "Physics/JoltConversions.h"
#include "Physics/PhysicsWorldImplementation.h"
#include "Reflection/GameCall.h"

#include <Jolt/Physics/Body/Body.h>

#include <algorithm>

namespace BrightBox3D::Physics
{
    using Reflection::GameCall;
    using Reflection::GameCallback;

    void ContactRecorder::OnContactAdded(const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings)
    {
        ContactEvent event;
        event.first = first.GetID();
        event.second = second.GetID();
        event.firstShape = manifold.mSubShapeID1.GetValue();
        event.secondShape = manifold.mSubShapeID2.GetValue();
        event.point = FromJoltPosition(manifold.GetWorldSpaceContactPointOn1(0));
        event.normal = FromJolt(manifold.mWorldSpaceNormal);
        event.relativeVelocity = FromJolt(second.GetLinearVelocity() - first.GetLinearVelocity());
        Record(event);
    }

    void ContactRecorder::OnContactRemoved(const JPH::SubShapeIDPair& pair)
    {
        ContactEvent event;
        event.first = pair.GetBody1ID();
        event.second = pair.GetBody2ID();
        event.firstShape = pair.GetSubShapeID1().GetValue();
        event.secondShape = pair.GetSubShapeID2().GetValue();
        event.added = false;
        Record(event);
    }

    std::vector<ContactEvent> ContactRecorder::Take()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::vector<ContactEvent> events;
        events.swap(m_events);
        return events;
    }

    void ContactRecorder::Record(const ContactEvent& event)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_events.push_back(event);
    }

    namespace
    {
        bool RecordTouch(ActiveContacts& contacts, const ContactEvent& event)
        {
            std::pair<uint32_t, uint32_t> bodies{ event.first.GetIndexAndSequenceNumber(), event.second.GetIndexAndSequenceNumber() };
            std::pair<uint32_t, uint32_t> shapes{ event.firstShape, event.secondShape };
            if (bodies.first > bodies.second)
            {
                std::swap(bodies.first, bodies.second);
                std::swap(shapes.first, shapes.second);
            }
            if (event.added)
            {
                std::set<std::pair<uint32_t, uint32_t>>& touching = contacts[bodies];
                touching.insert(shapes);
                return touching.size() == 1;
            }
            auto touching = contacts.find(bodies);
            if (touching == contacts.end() || touching->second.erase(shapes) == 0 || !touching->second.empty())
            {
                return false;
            }
            contacts.erase(touching);
            return true;
        }

        void Notify(Reflection::EngineObject& receiver, const CollisionInfo& info, bool added)
        {
            if (info.isTrigger)
            {
                GameCall::RunContact(receiver, added ? GameCallback::TriggerEnter : GameCallback::TriggerExit, info);
            }
            else
            {
                GameCall::RunContact(receiver, added ? GameCallback::CollisionEnter : GameCallback::CollisionExit, info);
            }
        }

        void NotifyObject(Level::LevelObject& target, Level::LevelObject& other, const ContactEvent& event, const Math::Vector3& normal, bool trigger)
        {
            CollisionInfo info;
            info.other = &other;
            info.point = event.point;
            info.normal = normal;
            info.relativeVelocity = event.relativeVelocity;
            info.isTrigger = trigger;
            Notify(target, info, event.added);
            const auto& components = target.GetComponents();
            size_t count = components.size();
            for (size_t i = 0; i < count && i < components.size(); ++i)
            {
                Level::LevelObjectComponent& component = *components[i];
                if (!component.IsEnabled() || component.IsPendingDestroy())
                {
                    continue;
                }
                Notify(component, info, event.added);
            }
        }
    }

    void PhysicsWorld::Implementation::DispatchContacts(Level::Level& level)
    {
        for (const ContactEvent& event : contacts.Take())
        {
            auto firstOwner = owners.find(event.first.GetIndexAndSequenceNumber());
            auto secondOwner = owners.find(event.second.GetIndexAndSequenceNumber());
            if (firstOwner == owners.end() || secondOwner == owners.end() || firstOwner->second == secondOwner->second)
            {
                continue;
            }
            if (!RecordTouch(activeContacts, event))
            {
                continue;
            }
            Level::LevelObject* first = level.FindObject(firstOwner->second);
            Level::LevelObject* second = level.FindObject(secondOwner->second);
            if (!first || !second)
            {
                continue;
            }
            auto isSensor = [&](JPH::BodyID body, const Core::Guid& owner)
            {
                auto record = records.find(owner);
                return record != records.end() && record->second.sensor == body;
            };
            bool trigger = isSensor(event.first, firstOwner->second) || isSensor(event.second, secondOwner->second);
            NotifyObject(*first, *second, event, -event.normal, trigger);
            NotifyObject(*second, *first, event, event.normal, trigger);
        }
    }
}
