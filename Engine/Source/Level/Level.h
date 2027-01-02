#pragma once

#include "Assets/AssetDatabase.h"
#include "Core/Event.h"
#include "Core/Guid.h"
#include "Level/LevelAssets.h"
#include "Level/LevelCollection.h"
#include "Level/LevelFileStamps.h"
#include "Level/LevelObject.h"
#include "Level/LevelSubsystem.h"
#include "Level/LevelTimers.h"
#include "Math/Quaternion.h"
#include "Math/Vector3.h"
#include "Reflection/GameCallback.h"
#include "Serialization/Json.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace DeimosForge::Level
{
    struct LevelObjectRuntimeState
    {
        Reflection::EngineObjectState engine;
        LevelObjectState object;
    };

    struct ComponentRuntimeState
    {
        Reflection::EngineObjectState engine;
        ComponentState component;
    };

    enum class InactiveObjects
    {
        Skip,
        Include
    };

    enum class Initialization
    {
        Immediate,
        Deferred
    };

    class Level
    {
    public:
        static constexpr const char* RuntimeCollectionName = "Runtime";

        static constexpr const char* UnnamedLevel = "Level";

        explicit Level(std::string name = UnnamedLevel);
        ~Level();

        Level(const Level&) = delete;
        Level& operator=(const Level&) = delete;

        static std::vector<Level*> GetAllLevels();
        static void Abandon(Level& level);

        LevelCollection* GetRuntimeCollection();
        Core::Result<LevelObject*> Spawn(const Assets::AssetReference<LevelObjectVariantAsset>& variant, const Math::Vector3& position, const Math::Quaternion& rotation, LevelObject* parent = nullptr);

        template <typename T>
        Core::Result<T*> Spawn(const Assets::AssetReference<LevelObjectVariantAsset>& variant, const Math::Vector3& position, const Math::Quaternion& rotation, LevelObject* parent = nullptr)
        {
            Core::Result<LevelObject*> spawned = Spawn(variant, position, rotation, parent);
            if (!spawned)
            {
                return spawned.GetError();
            }
            if (T* typed = Reflection::Cast<T>(*spawned))
            {
                return typed;
            }
            return Core::Error(Core::EngineText::NotLevelObjectType, spawned->GetName(), T::StaticType().GetName());
        }

        const std::string& GetName() const { return m_name; }
        void SetName(const std::string& name) { m_name = name; }
        const Core::Guid& GetAsset() const { return m_asset; }
        void SetAsset(const Core::Guid& asset) { m_asset = asset; }
        LevelFileStamps& GetFileStamps() { return m_fileStamps; }
        const LevelFileStamps& GetFileStamps() const { return m_fileStamps; }

        LevelCollection* AddCollection(const std::string& name, const Core::Guid& asset = {}, std::optional<size_t> position = std::nullopt);
        void RemoveCollection(LevelCollection* collection);
        LevelCollection* FindCollection(const Core::Guid& asset) const;
        LevelCollection* FindCollectionByName(const std::string& name) const;
        LevelCollection* GetDefaultCollection();
        const std::vector<std::unique_ptr<LevelCollection>>& GetCollections() const { return m_collections; }

        Core::Result<LevelObject*> CreateObject(const Reflection::TypeInfo& type, LevelCollection* collection = nullptr, LevelObject* parent = nullptr, const Core::Guid& id = {}, Initialization initialization = Initialization::Immediate);
        void NumberNewObjects() { m_numbersNewObjects = true; }
        Core::Guid NewObjectId();
        LevelObject* AdoptObject(std::unique_ptr<LevelObject> object, LevelCollection* collection, LevelObject* parent, Initialization initialization);
        void InitializeObject(LevelObject& object);
        void InitializeHierarchy(LevelObject& root);

        template <typename T>
        Core::Result<T*> CreateObject(LevelCollection* collection = nullptr, LevelObject* parent = nullptr)
        {
            Core::Result<LevelObject*> created = CreateObject(T::StaticType(), collection, parent);
            if (!created)
            {
                return created.GetError();
            }
            return static_cast<T*>(*created);
        }

        void DestroyObject(LevelObject* object);
        void DestroyObjectImmediate(LevelObject* object);
        void RemoveComponent(LevelObjectComponent& component);

        LevelObject* FindObject(const Core::Guid& id) const;
        void ReassignId(LevelObject& object, const Core::Guid& id);
        LevelObject* FindObjectByName(const std::string& name) const;
        const std::vector<std::unique_ptr<LevelObject>>& GetObjects() const { return m_objects; }
        size_t GetObjectCount() const { return m_objects.size(); }

        template <typename T>
        std::vector<T*> FindObjectsOfType() const
        {
            std::vector<T*> result;
            for (const auto& object : m_objects)
            {
                if (!object->IsPendingDestroy() && object->IsA(T::StaticType()))
                {
                    result.push_back(static_cast<T*>(object.get()));
                }
            }
            return result;
        }

        template <typename T>
        T* FindObjectOfType() const
        {
            for (const auto& object : m_objects)
            {
                if (!object->IsPendingDestroy() && object->IsA(T::StaticType()))
                {
                    return static_cast<T*>(object.get());
                }
            }
            return nullptr;
        }

        template <typename T>
        std::vector<T*> FindComponentsOfType(InactiveObjects inactive = InactiveObjects::Skip) const
        {
            std::vector<T*> result;
            for (const auto& object : m_objects)
            {
                if (object->IsPendingDestroy() || (inactive == InactiveObjects::Skip && !object->IsActiveInHierarchy()))
                {
                    continue;
                }
                if constexpr (std::is_same_v<T, Transform>)
                {
                    result.push_back(&object->GetTransform());
                }
                else
                {
                    for (const auto& component : object->GetComponents())
                    {
                        if (component->IsA(T::StaticType()) && !component->IsPendingDestroy() && (inactive == InactiveObjects::Include || component->IsEnabled()))
                        {
                            result.push_back(static_cast<T*>(component.get()));
                        }
                    }
                }
            }
            return result;
        }

        void ForEachObject(const std::function<void(LevelObject&)>& visitor) const;

        bool IsPlaying() const { return m_isPlaying; }
        bool IsEnding() const { return m_isEnding; }
        void BeginPlay();
        void Update(float deltaTime);
        void EndPlay();

        bool IsPaused() const { return m_isPaused; }
        void SetPaused(bool paused) { m_isPaused = paused; }
        void Step(float deltaTime);
        float GetTime() const { return m_time; }
        float GetUnscaledTime() const { return m_unscaledTime; }
        float GetDeltaTime() const { return m_deltaTime; }
        float GetUnscaledDeltaTime() const { return m_unscaledDeltaTime; }
        float GetFixedDeltaTime() const { return m_fixedDeltaTime; }
        void SetFixedDeltaTime(float fixedDeltaTime) { m_fixedDeltaTime = fixedDeltaTime > 0.0f ? fixedDeltaTime : m_fixedDeltaTime; }
        float GetTimeScale() const { return m_timeScale; }
        void SetTimeScale(float timeScale) { m_timeScale = timeScale < 0.0f ? 0.0f : timeScale; }
        float GetFixedInterpolation() const { return m_fixedAccumulator / m_fixedDeltaTime; }
        uint64_t GetFrameCount() const { return m_frameCount; }
        LevelTimers& GetTimers() { return m_timers; }

        template <typename T>
        T* GetSubsystem() const
        {
            for (const auto& subsystem : m_subsystems)
            {
                if (T* typed = Reflection::Cast<T>(subsystem.get()))
                {
                    return typed;
                }
            }
            return nullptr;
        }

        const std::vector<std::unique_ptr<LevelSubsystem>>& GetSubsystems() const { return m_subsystems; }
        void CreateSubsystems();

        uint64_t GetHierarchyRevision() const { return m_hierarchyRevision; }
        void MarkHierarchyChanged() { ++m_hierarchyRevision; }

        void RefreshEnabledState(LevelObject& object);
        void QueueIfPendingDestroy(LevelObject& object);
        void OnComponentAttached(LevelObjectComponent& component);
        void NotifyComponentAdded(LevelObjectComponent& component);
        void NotifyComponentRemoved(LevelObjectComponent& component);
        static void NotifyComponentAdded(LevelSubsystem& subsystem, LevelObjectComponent& component);
        static void NotifyComponentRemoved(LevelSubsystem& subsystem, LevelObjectComponent& component);
        void MoveToCollection(LevelObject& object, LevelCollection* collection);
        void SetRootCollection(LevelObject& root, LevelCollection* collection, std::optional<size_t> siblingPosition = std::nullopt);

        Reflection::EngineObject* CreateEngineObject(const Reflection::TypeInfo& type);
        void DestroyEngineObject(Reflection::EngineObject* object);
        void MoveEngineObject(Reflection::EngineObject& object, Level& target);
        const std::vector<std::unique_ptr<Reflection::EngineObject>>& GetEngineObjects() const { return m_engineObjects; }

        template <typename T>
        T* FindEngineObjectOfType() const
        {
            for (const auto& object : m_engineObjects)
            {
                T* typed = Reflection::Cast<T>(object.get());
                if (typed && !typed->IsPendingDestroy())
                {
                    return typed;
                }
            }
            return nullptr;
        }

        template <typename T>
        T* CreateEngineObject()
        {
            return Reflection::Cast<T>(CreateEngineObject(T::StaticType()));
        }

        static LevelObjectRuntimeState GetRuntimeState(const LevelObject& object);
        static void SetRuntimeState(LevelObject& object, const LevelObjectRuntimeState& state);
        static ComponentRuntimeState GetRuntimeState(const LevelObjectComponent& component);
        static void SetRuntimeState(LevelObjectComponent& component, const ComponentRuntimeState& state);
        static Reflection::EngineObjectState GetRuntimeState(const Reflection::EngineObject& object);
        static void SetRuntimeState(Reflection::EngineObject& object, const Reflection::EngineObjectState& state);
        static void AttachComponent(LevelObject& object, std::unique_ptr<LevelObjectComponent> component, std::optional<size_t> position = std::nullopt);

        std::unique_ptr<LevelObject> ReleaseObjectForReplacement(LevelObject& object, std::vector<LevelObject*>& children, std::vector<std::unique_ptr<LevelObjectComponent>>& components);
        void InstallReplacement(std::unique_ptr<LevelObject> replacement, const std::vector<LevelObject*>& children, LevelObject* parent, LevelCollection* collection, std::optional<size_t> siblingPosition);
        std::unique_ptr<LevelObjectComponent> ReleaseComponentForReplacement(LevelObject& object, size_t index);
        void InstallComponentReplacement(LevelObject& object, std::unique_ptr<LevelObjectComponent> component, size_t index);
        std::unique_ptr<Reflection::EngineObject> ReleaseEngineObjectForReplacement(size_t index);
        void RestoreObjectOrder(const std::vector<Core::Guid>& order);
        void InstallEngineObjectReplacement(std::unique_ptr<Reflection::EngineObject> replacement, size_t index);
        std::unique_ptr<LevelSubsystem> ReleaseSubsystemForReplacement(size_t index);
        void InstallSubsystemReplacement(std::unique_ptr<LevelSubsystem> replacement, size_t index);
        void NotifyAllComponentsAdded(LevelSubsystem& subsystem);
        void NotifyAllComponentsRemoved(LevelSubsystem& subsystem);
        void RemapReferences(const Reflection::ReferenceRemap& remap, const std::unordered_set<const Reflection::EngineObject*>& skip);
        void RemoveEmptyEngineObjects();

        Core::Event<LevelObject&> OnObjectCreated;
        Core::Event<LevelObject&> OnObjectDestroyed;

        Serialization::JsonDocument& GetSettings() { return m_settings; }
        const Serialization::JsonDocument& GetSettings() const { return m_settings; }

        void* GetUserData() const { return m_userData; }
        void SetUserData(void* userData) { m_userData = userData; }

    private:
        enum class EnabledNotification
        {
            Notify,
            Silent
        };

        enum class DestroyCallbacks
        {
            Call,
            Skip
        };

        enum class TickMode
        {
            Running,
            Stepping
        };

        struct DestroyOrder
        {
            std::vector<LevelObject*> objects;
            std::unordered_set<const LevelObject*> visited;
        };

        static constexpr int MaxLateDestroyCallbackPasses = 8;

        void ActivateForPlay(LevelObject& object);
        void ApplyEnabledState(LevelObject& object, EnabledNotification notification);
        void LoadComponent(LevelObjectComponent& component);
        void RunPendingStarts();
        void FlushDestroyed();
        void DiscardDestroyed();
        std::vector<LevelObject*> TopmostPendingDestroy() const;
        std::vector<std::unique_ptr<Reflection::EngineObject>> TakeDestroyedEngineObjects();
        void DestroyRoots(const LevelCollection& collection);
        void DestroyHierarchies(const std::vector<LevelObject*>& roots, DestroyCallbacks callbacks);
        void DestroyRecursive(LevelObject& object, DestroyCallbacks callbacks, DestroyOrder& order);
        void DestroyLateChildren(DestroyCallbacks callbacks, DestroyOrder& order);
        void FinalizeDestroy(const DestroyOrder& order);
        void NotifyDestroyed(const DestroyOrder& order);
        std::vector<LevelObject*> ReleaseLateChildren(const DestroyOrder& order);
        void RemoveFromHierarchy(LevelObject& object);
        static std::vector<LevelObject*> FindLateChildren(const DestroyOrder& order);
        void Tick(float deltaTime, TickMode mode);
        void RunFixedSteps(TickMode mode);
        void DispatchUpdate(Reflection::GameCallback callback, float deltaTime);
        void StartObject(Reflection::EngineObject& object);
        void LoadEngineObject(Reflection::EngineObject& object);
        static bool IsUpdatable(const Reflection::EngineObject& object);

        std::string m_name;
        Core::Guid m_asset;
        LevelFileStamps m_fileStamps;
        std::vector<std::unique_ptr<LevelCollection>> m_collections;
        std::vector<std::unique_ptr<LevelObject>> m_objects;
        std::unordered_map<Core::Guid, LevelObject*> m_index;
        std::vector<std::unique_ptr<LevelSubsystem>> m_subsystems;
        std::vector<std::unique_ptr<Reflection::EngineObject>> m_engineObjects;
        std::vector<LevelObject*> m_pendingDestroy;
        std::vector<LevelObjectComponent*> m_pendingComponentDestroy;
        std::unordered_set<Core::Guid> m_replacedPendingDestroy;
        bool m_isPlaying = false;
        bool m_numbersNewObjects = false;
        bool m_isPaused = false;
        bool m_isEnding = false;
        float m_time = 0.0f;
        float m_unscaledTime = 0.0f;
        float m_deltaTime = 0.0f;
        float m_unscaledDeltaTime = 0.0f;
        float m_fixedDeltaTime = 1.0f / 60.0f;
        float m_fixedAccumulator = 0.0f;
        float m_timeScale = 1.0f;
        uint64_t m_frameCount = 0;
        uint64_t m_numberedObjectCount = 0;
        uint64_t m_hierarchyRevision = 0;
        void* m_userData = nullptr;
        LevelTimers m_timers{ *this };
        Serialization::JsonDocument m_settings;
    };
}
