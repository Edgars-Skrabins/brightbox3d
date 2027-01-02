#include "Level/Level.h"

#include "Core/EngineText.h"
#include "Core/Hash.h"
#include "Core/Log.h"
#include "Level/LevelSerializer.h"
#include "Level/ProfileMarkers.h"
#include "Reflection/GameCall.h"

#include <algorithm>
#include <iterator>
#include <unordered_set>

namespace DeimosForge::Level
{
    using Reflection::GameCall;
    using Reflection::GameCallback;

    Core::Result<LevelObject*> Level::CreateObject(const Reflection::TypeInfo& type, LevelCollection* collection, LevelObject* parent, const Core::Guid& id, Initialization initialization)
    {
        if (!type.IsA(LevelObject::StaticType()))
        {
            return Core::Error(Core::EngineText::NotLevelObjectType, type.GetName(), LevelObject::StaticType().GetName());
        }
        std::unique_ptr<Reflection::EngineObject> created(type.CreateInstance());
        if (!created)
        {
            return Core::Error(type.IsAbstract() ? Core::EngineText::TypeAbstract : Core::EngineText::ConstructorFailed, type.GetName());
        }
        std::unique_ptr<LevelObject> object(static_cast<LevelObject*>(created.release()));
        object->m_state.id = id.IsValid() ? id : NewObjectId();
        object->m_state.name = type.GetName();
        return AdoptObject(std::move(object), collection, parent, initialization);
    }

    Core::Guid Level::NewObjectId()
    {
        if (!m_numbersNewObjects)
        {
            return Core::Guid::Generate();
        }
        ++m_numberedObjectCount;
        uint64_t high = Core::HashBytes(&m_numberedObjectCount, sizeof(m_numberedObjectCount));
        return { high, Core::HashBytes(&high, sizeof(high)) };
    }

    LevelObject* Level::AdoptObject(std::unique_ptr<LevelObject> object, LevelCollection* collection, LevelObject* parent, Initialization initialization)
    {
        if (m_index.count(object->GetId()))
        {
            Core::Log::Warning(Core::Text(Core::EngineText::ObjectIdCollision, object->GetName()));
            object->m_state.id = Core::Guid::Generate();
        }
        if (parent && parent->m_level != this)
        {
            parent = nullptr;
        }
        if (parent)
        {
            collection = parent->m_collection;
        }
        if (!collection)
        {
            collection = GetDefaultCollection();
        }

        LevelObject* raw = object.get();
        raw->m_level = this;
        raw->m_collection = collection;
        raw->m_parent = parent;
        raw->m_transform.m_owner = raw;
        if (parent)
        {
            parent->m_children.push_back(raw);
        }
        else
        {
            collection->AddRoot(raw);
        }
        raw->m_transform.MarkDirty();
        m_index[raw->GetId()] = raw;
        m_objects.push_back(std::move(object));

        for (const auto& component : raw->m_components)
        {
            component->m_owner = raw;
            NotifyComponentAdded(*component);
        }

        MarkHierarchyChanged();
        OnObjectCreated.Broadcast(*raw);
        if (initialization == Initialization::Immediate)
        {
            InitializeObject(*raw);
        }
        return raw;
    }

    void Level::ReassignId(LevelObject& object, const Core::Guid& id)
    {
        if (object.m_level != this || object.GetId() == id || m_index.count(id))
        {
            return;
        }
        for (const auto& component : object.m_components)
        {
            NotifyComponentRemoved(*component);
        }
        m_index.erase(object.GetId());
        object.m_state.id = id;
        m_index[id] = &object;
        for (const auto& component : object.m_components)
        {
            NotifyComponentAdded(*component);
        }
        MarkHierarchyChanged();
    }

    void Level::InitializeObject(LevelObject& object)
    {
        size_t count = object.m_components.size();
        GameCall::Run(object, GameCallback::Initialize);
        for (size_t i = 0; i < count && i < object.m_components.size(); ++i)
        {
            GameCall::Run(*object.m_components[i], GameCallback::Initialize);
        }
        if (m_isPlaying)
        {
            ActivateForPlay(object);
        }
    }

    void Level::ActivateForPlay(LevelObject& object)
    {
        if (!object.IsActiveInHierarchy() || object.m_engineState.isPendingDestroy)
        {
            return;
        }
        if (!object.m_engineState.hasLoaded)
        {
            object.m_engineState.hasLoaded = true;
            GameCall::Run(object, GameCallback::GameLoad);
        }
        for (size_t i = 0; i < object.m_components.size() && object.IsActiveInHierarchy(); ++i)
        {
            LoadComponent(*object.m_components[i]);
        }
        ApplyEnabledState(object, EnabledNotification::Notify);
    }

    void Level::DestroyObject(LevelObject* object)
    {
        if (!object || object->m_level != this || object->m_engineState.isPendingDestroy)
        {
            return;
        }
        if (!m_isPlaying)
        {
            DestroyObjectImmediate(object);
            return;
        }
        std::function<void(LevelObject&)> mark = [&](LevelObject& target)
        {
            target.m_engineState.isPendingDestroy = true;
            for (LevelObject* child : target.m_children)
            {
                mark(*child);
            }
        };
        mark(*object);
        m_pendingDestroy.push_back(object);
    }

    void Level::QueueIfPendingDestroy(LevelObject& object)
    {
        if (m_isPlaying && object.m_engineState.isPendingDestroy && std::ranges::find(m_pendingDestroy, &object) == m_pendingDestroy.end())
        {
            m_pendingDestroy.push_back(&object);
        }
    }

    void Level::DestroyHierarchies(const std::vector<LevelObject*>& roots, DestroyCallbacks callbacks)
    {
        DestroyOrder order;
        for (LevelObject* root : roots)
        {
            DestroyRecursive(*root, callbacks, order);
        }
        DestroyLateChildren(callbacks, order);
        FinalizeDestroy(order);
    }

    void Level::DestroyRecursive(LevelObject& object, DestroyCallbacks callbacks, DestroyOrder& order)
    {
        if (!order.visited.insert(&object).second)
        {
            return;
        }
        object.m_engineState.isPendingDestroy = true;
        std::vector<LevelObject*> children = object.m_children;
        for (LevelObject* child : children)
        {
            DestroyRecursive(*child, callbacks, order);
        }
        if (callbacks == DestroyCallbacks::Call)
        {
            for (size_t i = 0; i < object.m_components.size(); ++i)
            {
                LevelObjectComponent& component = *object.m_components[i];
                if (component.m_engineState.isEnabledState)
                {
                    component.m_engineState.isEnabledState = false;
                    GameCall::Run(component, GameCallback::Disable);
                }
            }
            if (object.m_engineState.isEnabledState)
            {
                object.m_engineState.isEnabledState = false;
                GameCall::Run(object, GameCallback::Disable);
            }
            for (size_t i = 0; i < object.m_components.size(); ++i)
            {
                GameCall::Run(*object.m_components[i], GameCallback::Destroy);
            }
            GameCall::Run(object, GameCallback::Destroy);
        }
        order.objects.push_back(&object);
    }

    std::vector<LevelObject*> Level::FindLateChildren(const DestroyOrder& order)
    {
        std::vector<LevelObject*> late;
        for (const LevelObject* object : order.objects)
        {
            std::ranges::copy_if(object->m_children, std::back_inserter(late), [&](const LevelObject* child) { return !order.visited.contains(child); });
        }
        return late;
    }

    void Level::DestroyLateChildren(DestroyCallbacks callbacks, DestroyOrder& order)
    {
        std::vector<LevelObject*> late = FindLateChildren(order);
        for (int pass = 0; !late.empty(); ++pass)
        {
            for (LevelObject* child : late)
            {
                DestroyRecursive(*child, pass < MaxLateDestroyCallbackPasses ? callbacks : DestroyCallbacks::Skip, order);
            }
            late = FindLateChildren(order);
        }
    }

    void Level::NotifyDestroyed(const DestroyOrder& order)
    {
        for (LevelObject* object : order.objects)
        {
            OnObjectDestroyed.Broadcast(*object);
            for (size_t i = 0; i < object->m_components.size(); ++i)
            {
                NotifyComponentRemoved(*object->m_components[i]);
            }
        }
    }

    std::vector<LevelObject*> Level::ReleaseLateChildren(const DestroyOrder& order)
    {
        std::vector<LevelObject*> late = FindLateChildren(order);
        for (LevelObject* child : late)
        {
            Math::Matrix4 world = child->m_transform.GetWorldMatrix();
            child->m_parent = nullptr;
            if (child->m_collection)
            {
                child->m_collection->AddRoot(child);
            }
            child->m_transform.SetWorldMatrix(world);
        }
        return late;
    }

    void Level::RemoveFromHierarchy(LevelObject& object)
    {
        if (object.m_parent)
        {
            std::erase(object.m_parent->m_children, &object);
        }
        else if (object.m_collection)
        {
            object.m_collection->RemoveRoot(&object);
        }
        object.m_children.clear();
        m_index.erase(object.GetId());
    }

    void Level::FinalizeDestroy(const DestroyOrder& order)
    {
        m_timers.RemoveDestroyed();
        NotifyDestroyed(order);
        std::vector<LevelObject*> late = ReleaseLateChildren(order);
        for (LevelObject* object : order.objects)
        {
            RemoveFromHierarchy(*object);
        }
        auto isDoomed = [&](const LevelObject* object) { return order.visited.contains(object); };
        std::erase_if(m_pendingDestroy, isDoomed);
        std::erase_if(m_pendingComponentDestroy, [&](const LevelObjectComponent* component) { return isDoomed(component->GetOwner()); });
        auto firstDoomed = std::stable_partition(m_objects.begin(), m_objects.end(), [&](const auto& entry) { return !isDoomed(entry.get()); });
        std::vector<std::unique_ptr<LevelObject>> removed(std::make_move_iterator(firstDoomed), std::make_move_iterator(m_objects.end()));
        m_objects.erase(firstDoomed, m_objects.end());
        MarkHierarchyChanged();
        for (LevelObject* child : late)
        {
            DestroyObject(child);
        }
        for (std::unique_ptr<LevelObject>& object : removed)
        {
            GameCall::Delete(std::move(object));
        }
    }

    void Level::DestroyObjectImmediate(LevelObject* object)
    {
        if (!object || object->m_level != this)
        {
            return;
        }
        DestroyHierarchies({ object }, m_isPlaying ? DestroyCallbacks::Call : DestroyCallbacks::Skip);
    }

    void Level::DestroyRoots(const LevelCollection& collection)
    {
        for (int pass = 0; !collection.GetRoots().empty(); ++pass)
        {
            DestroyCallbacks callbacks = m_isPlaying && pass < MaxLateDestroyCallbackPasses ? DestroyCallbacks::Call : DestroyCallbacks::Skip;
            std::vector<LevelObject*> roots = collection.GetRoots();
            for (LevelObject* root : roots)
            {
                if (std::ranges::find(collection.GetRoots(), root) != collection.GetRoots().end())
                {
                    DestroyHierarchies({ root }, callbacks);
                }
            }
        }
    }

    std::vector<std::unique_ptr<Reflection::EngineObject>> Level::TakeDestroyedEngineObjects()
    {
        std::vector<std::unique_ptr<Reflection::EngineObject>> doomed;
        for (auto it = m_engineObjects.begin(); it != m_engineObjects.end();)
        {
            if (*it && (*it)->m_engineState.isPendingDestroy)
            {
                doomed.push_back(std::move(*it));
                it = m_engineObjects.erase(it);
            }
            else
            {
                ++it;
            }
        }
        m_timers.RemoveDestroyed();
        return doomed;
    }

    void Level::DiscardDestroyed()
    {
        for (std::unique_ptr<Reflection::EngineObject>& doomed : TakeDestroyedEngineObjects())
        {
            GameCall::Delete(std::move(doomed));
        }
        std::vector<LevelObjectComponent*> components;
        components.swap(m_pendingComponentDestroy);
        for (LevelObjectComponent* component : components)
        {
            NotifyComponentRemoved(*component);
            GameCall::Delete(component->m_owner->DetachComponent(component));
        }
        DestroyHierarchies(TopmostPendingDestroy(), DestroyCallbacks::Skip);
    }

    std::vector<LevelObject*> Level::TopmostPendingDestroy() const
    {
        std::vector<LevelObject*> topmost;
        for (LevelObject* root : m_pendingDestroy)
        {
            bool nested = std::any_of(m_pendingDestroy.begin(), m_pendingDestroy.end(), [&](const LevelObject* other) { return other != root && root->IsDescendantOf(other); });
            if (!nested)
            {
                topmost.push_back(root);
            }
        }
        return topmost;
    }

    void Level::FlushDestroyed()
    {
        Core::ProfileScope scope(ProfileMarkers::Destroy);
        for (std::unique_ptr<Reflection::EngineObject>& doomed : TakeDestroyedEngineObjects())
        {
            if (doomed->m_engineState.hasLoaded)
            {
                GameCall::Run(*doomed, GameCallback::GameEnd);
            }
            GameCall::Run(*doomed, GameCallback::Destroy);
            GameCall::Delete(std::move(doomed));
        }
        if (!m_pendingComponentDestroy.empty())
        {
            std::vector<LevelObjectComponent*> components;
            components.swap(m_pendingComponentDestroy);
            m_timers.RemoveDestroyed();
            for (LevelObjectComponent* component : components)
            {
                LevelObject* owner = component->m_owner;
                if (!owner || owner->m_engineState.isPendingDestroy)
                {
                    continue;
                }
                if (component->m_engineState.isEnabledState)
                {
                    component->m_engineState.isEnabledState = false;
                    GameCall::Run(*component, GameCallback::Disable);
                }
                GameCall::Run(*component, GameCallback::Destroy);
                NotifyComponentRemoved(*component);
                GameCall::Delete(owner->DetachComponent(component));
            }
        }
        if (!m_pendingDestroy.empty())
        {
            DestroyHierarchies(TopmostPendingDestroy(), DestroyCallbacks::Call);
        }
    }

    Reflection::EngineObject* Level::CreateEngineObject(const Reflection::TypeInfo& type)
    {
        if (type.IsA(LevelObject::StaticType()) || type.IsA(LevelObjectComponent::StaticType()))
        {
            Core::Log::Error(Core::Text(Core::EngineText::WorldTypeAsEngineObject, type.GetName(), LevelObject::StaticType().GetName()));
            return nullptr;
        }
        std::unique_ptr<Reflection::EngineObject> object(type.CreateInstance());
        if (!object)
        {
            Core::Log::Error(Core::Text(type.IsAbstract() ? Core::EngineText::TypeAbstract : Core::EngineText::ConstructorFailed, type.GetName()));
            return nullptr;
        }
        Reflection::EngineObject* raw = object.get();
        raw->m_level = this;
        m_engineObjects.push_back(std::move(object));
        if (m_isPlaying)
        {
            LoadEngineObject(*raw);
        }
        return raw;
    }

    void Level::DestroyEngineObject(Reflection::EngineObject* object)
    {
        auto it = std::find_if(m_engineObjects.begin(), m_engineObjects.end(), [&](const auto& entry) { return entry.get() == object; });
        if (it == m_engineObjects.end() || object->m_engineState.isPendingDestroy)
        {
            return;
        }
        object->m_engineState.isPendingDestroy = true;
        if (!m_isPlaying)
        {
            std::unique_ptr<Reflection::EngineObject> doomed = std::move(*it);
            m_engineObjects.erase(it);
            GameCall::Run(*doomed, GameCallback::Destroy);
            GameCall::Delete(std::move(doomed));
        }
    }

    void Level::MoveEngineObject(Reflection::EngineObject& object, Level& target)
    {
        auto it = std::ranges::find(m_engineObjects, &object, &std::unique_ptr<Reflection::EngineObject>::get);
        if (it == m_engineObjects.end())
        {
            return;
        }
        object.m_level = &target;
        target.m_engineObjects.push_back(std::move(*it));
        m_engineObjects.erase(it);
    }

    Core::Result<LevelObject*> Level::Spawn(const Assets::AssetReference<LevelObjectVariantAsset>& variant, const Math::Vector3& position, const Math::Quaternion& rotation, LevelObject* parent)
    {
        LevelCollection* collection = parent ? parent->GetCollection() : (m_isPlaying ? GetRuntimeCollection() : GetDefaultCollection());
        Core::Result<LevelObject*> object = LevelSerializer::Instantiate(*this, variant.guid, collection, parent, {}, Initialization::Deferred);
        if (!object)
        {
            return object;
        }
        object->GetTransform().SetPositionAndRotation(position, rotation);
        InitializeHierarchy(**object);
        return object;
    }

    void Level::InitializeHierarchy(LevelObject& root)
    {
        InitializeObject(root);
        std::vector<LevelObject*> children = root.GetChildren();
        for (LevelObject* child : children)
        {
            InitializeHierarchy(*child);
        }
    }
}
