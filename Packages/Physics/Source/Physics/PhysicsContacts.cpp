#include "Physics/PhysicsContacts.h"

#include "Level/Level.h"
#include "Physics/CollisionInfo.h"
#include "Physics/JoltConversions.h"
#include "Physics/PhysicsWorldImplementation.h"
#include "Reflection/GameCall.h"

#include <Jolt/Physics/Body/Body.h>

#include <algorithm>
#include <iterator>

namespace DeimosForge::Physics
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
        std::pair<ContactPoint, ContactPoint> ContactOf(const ContactEvent& event)
        {
            ContactPoint first{ event.first.GetIndexAndSequenceNumber(), event.firstShape };
            ContactPoint second{ event.second.GetIndexAndSequenceNumber(), event.secondShape };
            return std::minmax<ContactPoint>({ first, second });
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

        void NotifyObject(Level::Level& level, const Core::Guid& targetId, const Core::Guid& otherId, const ContactEvent& event, const Math::Vector3& normal, bool trigger)
        {
            CollisionInfo info;
            Level::LevelObject* target = nullptr;
            auto findBoth = [&]
            {
                target = level.FindObject(targetId);
                info.other = level.FindObject(otherId);
                return target && info.other;
            };
            info.point = event.point;
            info.normal = normal;
            info.relativeVelocity = event.relativeVelocity;
            info.isTrigger = trigger;
            if (!findBoth())
            {
                return;
            }
            Notify(*target, info, event.added);
            size_t count = findBoth() ? target->GetComponents().size() : 0;
            for (size_t i = 0; i < count && findBoth() && i < target->GetComponents().size(); ++i)
            {
                Level::LevelObjectComponent& component = *target->GetComponents()[i];
                if (!component.IsEnabled() || component.IsPendingDestroy())
                {
                    continue;
                }
                Notify(component, info, event.added);
            }
        }

        void NotifyTouches(Level::Level& level, const std::vector<Touch>& touches)
        {
            for (const Touch& touch : touches)
            {
                NotifyObject(level, touch.first, touch.second, touch.event, -touch.event.normal, touch.isTrigger);
                NotifyObject(level, touch.second, touch.first, touch.event, touch.event.normal, touch.isTrigger);
            }
        }

        Touch EndedTouch(const Touch& touch)
        {
            Touch ended = touch;
            ended.event = {};
            ended.event.added = false;
            return ended;
        }
    }

    void PhysicsWorld::Implementation::RecordContact(const ContactEvent& event)
    {
        auto firstOwner = owners.find(event.first.GetIndexAndSequenceNumber());
        auto secondOwner = owners.find(event.second.GetIndexAndSequenceNumber());
        if (firstOwner == owners.end() || secondOwner == owners.end() || firstOwner->second == secondOwner->second)
        {
            return;
        }
        bool isTrigger = records.at(firstOwner->second).sensor == event.first || records.at(secondOwner->second).sensor == event.second;
        auto [low, high] = std::minmax(firstOwner->second, secondOwner->second);
        TouchKey key{ low, high, isTrigger };
        if (!event.added)
        {
            auto touch = touches.find(key);
            if (touch != touches.end() && touch->second.contacts.erase(ContactOf(event)) > 0 && !IsAwake(ContactOf(event)))
            {
                touch->second.sleepingContacts.insert(ContactOf(event));
            }
            return;
        }
        Touch& touch = touches[key];
        if (touch.contacts.empty())
        {
            touch.first = firstOwner->second;
            touch.second = secondOwner->second;
            touch.isTrigger = isTrigger;
            touch.event = event;
        }
        touch.contacts.insert(ContactOf(event));
    }

    bool PhysicsWorld::Implementation::IsAwake(const std::pair<ContactPoint, ContactPoint>& contact) const
    {
        const JPH::BodyInterface& bodies = system->GetBodyInterface();
        return bodies.IsActive(JPH::BodyID(contact.first.first)) || bodies.IsActive(JPH::BodyID(contact.second.first));
    }

    void PhysicsWorld::Implementation::DropContacts(JPH::BodyID body)
    {
        uint32_t id = body.GetIndexAndSequenceNumber();
        auto isOfBody = [id](const auto& contact) { return contact.first.first == id || contact.second.first == id; };
        for (auto& [key, touch] : touches)
        {
            std::erase_if(touch.contacts, isOfBody);
            std::erase_if(touch.sleepingContacts, isOfBody);
        }
    }

    void PhysicsWorld::Implementation::ReleaseWokenContacts()
    {
        for (auto& [key, touch] : touches)
        {
            std::erase_if(touch.sleepingContacts, [this](const auto& contact) { return IsAwake(contact); });
        }
    }

    void PhysicsWorld::Implementation::DispatchContacts(Level::Level& level)
    {
        for (const ContactEvent& event : contacts.Take())
        {
            RecordContact(event);
        }
        std::vector<Touch> changes;
        for (auto it = touches.begin(); it != touches.end();)
        {
            Touch& touch = it->second;
            bool isTouching = !touch.contacts.empty() || !touch.sleepingContacts.empty();
            if (isTouching != touch.isReported)
            {
                changes.push_back(isTouching ? touch : EndedTouch(touch));
                touch.isReported = isTouching;
            }
            it = isTouching ? std::next(it) : touches.erase(it);
        }
        NotifyTouches(level, changes);
    }

    void PhysicsWorld::Implementation::EndTouchesOfDestroyedObjects(Level::Level& level)
    {
        auto isDestroyed = [&](const Core::Guid& id)
        {
            const Level::LevelObject* object = level.FindObject(id);
            return !object || object->IsPendingDestroy();
        };
        std::vector<Touch> ended;
        for (auto it = touches.begin(); it != touches.end();)
        {
            const Touch& touch = it->second;
            if (!isDestroyed(touch.first) && !isDestroyed(touch.second))
            {
                ++it;
                continue;
            }
            if (touch.isReported)
            {
                ended.push_back(EndedTouch(touch));
            }
            it = touches.erase(it);
        }
        NotifyTouches(level, ended);
    }
}
