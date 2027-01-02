#include "Level/ObjectReplacer.h"

#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Level/MissingComponent.h"
#include "Reflection/GameCall.h"
#include "Reflection/TypeRegistry.h"
#include "Serialization/ObjectSerializer.h"

#include <algorithm>
#include <iterator>
#include <tuple>
#include <unordered_set>

namespace DeimosForge::Level
{
    namespace
    {
        using ObjectFilter = std::function<bool(const Reflection::EngineObject&)>;

        const Reflection::ReferenceRemap NoRemap;

        Reflection::ReferenceList SaveReferences(Reflection::EngineObject& object)
        {
            Reflection::ReferenceList references;
            Reflection::ReferenceCarrier carrier(Reflection::ReferenceCarrier::Mode::Save, references, NoRemap);
            Reflection::GameCall::Invoke(object, Reflection::GameCallback::CarryReferences, [&] { object.CarryReferences(carrier); });
            return references;
        }

        struct PendingReferences
        {
            Reflection::EngineObject* object = nullptr;
            Reflection::ReferenceList* references = nullptr;
        };

        int Depth(const LevelObject& object)
        {
            int depth = 0;
            for (const LevelObject* parent = object.GetParent(); parent; parent = parent->GetParent())
            {
                ++depth;
            }
            return depth;
        }

        std::string SerializeToString(const Reflection::EngineObject& object)
        {
            Serialization::JsonDocument document;
            Serialization::SerializeProperties(object, document, document.GetAllocator());
            return Serialization::WriteJson(document, Serialization::JsonFormat::Compact);
        }

        void Deserialize(Reflection::EngineObject& object, const std::string& data)
        {
            Serialization::JsonDocument document;
            if (Serialization::ParseJson(data, document))
            {
                Serialization::DeserializeProperties(object, document);
            }
        }

        const Reflection::TypeInfo* FindCreatable(const std::string& typeName, const Reflection::TypeInfo& base)
        {
            const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(typeName);
            return type && type->IsA(base) && !type->IsAbstract() ? type : nullptr;
        }

        bool HasReturned(const Reflection::EngineObject& object)
        {
            if (const auto* component = Reflection::Cast<MissingComponent>(&object))
            {
                return FindCreatable(component->GetMissingTypeName(), LevelObjectComponent::StaticType());
            }
            const auto* levelObject = Reflection::Cast<LevelObject>(&object);
            return levelObject && !levelObject->GetMissingTypeName().empty() && FindCreatable(levelObject->GetMissingTypeName(), LevelObject::StaticType());
        }

        void SaveType(const LevelObjectComponent& component, ReplacedComponent& entry)
        {
            const auto* missing = Reflection::Cast<MissingComponent>(&component);
            entry.typeName = missing ? missing->GetMissingTypeName() : component.GetType().GetName();
            entry.data = missing ? missing->GetData() : SerializeToString(component);
        }

        void SaveType(const LevelObject& object, ReplacedObject& record)
        {
            bool missing = !object.GetMissingTypeName().empty();
            record.typeName = missing ? object.GetMissingTypeName() : object.GetType().GetName();
            record.brainData = missing ? object.GetMissingTypeData() : SerializeToString(object);
        }

        std::unique_ptr<LevelObjectComponent> CreateComponent(const ReplacedComponent& entry)
        {
            const Reflection::TypeInfo* type = FindCreatable(entry.typeName, LevelObjectComponent::StaticType());
            std::unique_ptr<LevelObjectComponent> component;
            if (type)
            {
                component.reset(static_cast<LevelObjectComponent*>(type->CreateInstance()));
            }
            if (component)
            {
                Deserialize(*component, entry.data);
            }
            else
            {
                Core::Log::Warning(Core::Text(Core::EngineText::ReloadComponentMissing, entry.typeName));
                auto missing = std::make_unique<MissingComponent>();
                missing->SetMissing(entry.typeName, entry.data);
                component = std::move(missing);
            }
            Level::SetRuntimeState(*component, entry.state);
            return component;
        }

        std::unique_ptr<LevelObject> CreateObject(const ReplacedObject& record)
        {
            const Reflection::TypeInfo* type = FindCreatable(record.typeName, LevelObject::StaticType());
            bool missing = !type;
            std::unique_ptr<LevelObject> object(missing ? nullptr : static_cast<LevelObject*>(type->CreateInstance()));
            if (!object)
            {
                missing = true;
                object = std::make_unique<LevelObject>();
            }
            Level::SetRuntimeState(*object, record.state);
            Serialization::CopyProperties(record.transform, object->GetTransform());
            Level::SetRuntimeState(object->GetTransform(), record.transformState);
            if (missing)
            {
                Core::Log::Warning(Core::Text(Core::EngineText::ReloadObjectTypeMissing, record.typeName, record.state.object.name));
                object->SetMissingType(record.typeName, record.brainData);
            }
            else
            {
                Deserialize(*object, record.brainData);
            }
            return object;
        }

        std::unique_ptr<Reflection::EngineObject> CreateEngineObject(const ReplacedEngineObject& record)
        {
            for (const std::string& typeName : record.typeNames)
            {
                const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(typeName);
                if (!type || type->IsAbstract())
                {
                    continue;
                }
                std::unique_ptr<Reflection::EngineObject> object(type->CreateInstance());
                if (!object)
                {
                    continue;
                }
                if (typeName == record.typeNames.front())
                {
                    Deserialize(*object, record.data);
                }
                else
                {
                    Core::Log::Warning(Core::Text(Core::EngineText::ReloadTypeFallback, record.typeNames.front(), typeName));
                }
                Level::SetRuntimeState(*object, record.state);
                return object;
            }
            Core::Log::Warning(Core::Text(Core::EngineText::ReloadTypeRemoved, record.typeNames.front()));
            return nullptr;
        }

        std::unique_ptr<LevelSubsystem> CreateSubsystem(const ReplacedEngineObject& record)
        {
            const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(record.typeNames.front());
            std::unique_ptr<LevelSubsystem> subsystem = type ? LevelSubsystemRegistry::Create(*type, *record.level) : nullptr;
            if (!subsystem)
            {
                Core::Log::Warning(Core::Text(Core::EngineText::ReloadTypeRemoved, record.typeNames.front()));
                return nullptr;
            }
            Deserialize(*subsystem, record.data);
            Level::SetRuntimeState(*subsystem, record.state);
            return subsystem;
        }

        ReplacedEngineObject SaveEngineObject(Level& level, Reflection::EngineObject& object, size_t index)
        {
            ReplacedEngineObject record;
            record.level = &level;
            record.index = index;
            for (const Reflection::TypeInfo* type = &object.GetType(); type; type = type->GetBase())
            {
                record.typeNames.push_back(type->GetName());
            }
            record.data = SerializeToString(object);
            record.references = SaveReferences(object);
            record.state = Level::GetRuntimeState(object);
            record.state.hasFailed = false;
            record.oldAddress = &object;
            return record;
        }

        void ExtractSubsystems(Level& level, const ObjectReplacer::Predicate& isReplaced, ReplacementBatch& batch)
        {
            size_t position = 0;
            for (size_t index = 0; index < level.GetSubsystems().size(); ++position)
            {
                LevelSubsystem& subsystem = *level.GetSubsystems()[index];
                if (!isReplaced(subsystem.GetType()))
                {
                    ++index;
                    continue;
                }
                level.NotifyAllComponentsRemoved(subsystem);
                ReplacedEngineObject record = SaveEngineObject(level, subsystem, position);
                record.old = level.ReleaseSubsystemForReplacement(index);
                batch.subsystems.push_back(std::move(record));
            }
        }

        void ExtractEngineObjects(Level& level, const ObjectReplacer::Predicate& isReplaced, ReplacementBatch& batch)
        {
            const auto& objects = level.GetEngineObjects();
            for (size_t index = 0; index < objects.size(); ++index)
            {
                Reflection::EngineObject& object = *objects[index];
                if (!isReplaced(object.GetType()))
                {
                    continue;
                }
                ReplacedEngineObject record = SaveEngineObject(level, object, index);
                record.old = level.ReleaseEngineObjectForReplacement(index);
                batch.engineObjects.push_back(std::move(record));
            }
        }

        void ExtractObjects(Level& level, const ObjectFilter& isReplaced, ReplacementBatch& batch)
        {
            std::vector<ReplacedObject>& records = batch.objects;
            std::vector<LevelObject*> affected;
            std::vector<Core::Guid>& order = batch.objectOrder[&level];
            for (const auto& object : level.GetObjects())
            {
                order.push_back(object->GetId());
                const auto& components = object->GetComponents();
                bool brain = isReplaced(*object);
                bool component = std::any_of(components.begin(), components.end(), [&](const auto& entry) { return isReplaced(*entry); });
                if (brain || component)
                {
                    affected.push_back(object.get());
                }
            }

            size_t first = records.size();
            for (LevelObject* object : affected)
            {
                ReplacedObject record;
                record.level = &level;
                record.id = object->GetId();
                record.parentId = object->GetParent() ? object->GetParent()->GetId() : Core::Guid{};
                record.collection = object->GetCollection();
                record.siblingIndex = object->GetSiblingIndex();
                record.depth = Depth(*object);
                record.replaceBrain = isReplaced(*object);
                record.oldAddress = object;
                record.oldTransform = &object->GetTransform();
                records.push_back(std::move(record));
            }

            for (size_t i = first; i < records.size(); ++i)
            {
                ReplacedObject& record = records[i];
                LevelObject* object = level.FindObject(record.id);
                if (!object)
                {
                    continue;
                }
                const auto& components = object->GetComponents();
                for (size_t index = 0; index < components.size(); ++index)
                {
                    LevelObjectComponent& component = *components[index];
                    bool replaced = isReplaced(component);
                    if (!replaced && !record.replaceBrain)
                    {
                        continue;
                    }
                    ReplacedComponent entry;
                    entry.state = Level::GetRuntimeState(component);
                    entry.index = index;
                    entry.oldAddress = &component;
                    if (replaced)
                    {
                        entry.state.engine.hasFailed = false;
                        SaveType(component, entry);
                        entry.references = SaveReferences(component);
                    }
                    record.components.push_back(std::move(entry));
                }

                if (record.replaceBrain)
                {
                    SaveType(*object, record);
                    record.references = SaveReferences(*object);
                    record.state = Level::GetRuntimeState(*object);
                    record.state.engine.hasFailed = false;
                    record.state.object.missingTypeName.clear();
                    record.state.object.missingTypeData.clear();
                    Serialization::CopyProperties(object->GetTransform(), record.transform);
                    record.transformState = Level::GetRuntimeState(object->GetTransform());
                    std::vector<LevelObject*> children;
                    std::vector<std::unique_ptr<LevelObjectComponent>> released;
                    record.oldBrain = level.ReleaseObjectForReplacement(*object, children, released);
                    std::ranges::transform(children, std::back_inserter(record.children), [](const LevelObject* child) { return child->GetId(); });
                    for (size_t index = 0; index < released.size(); ++index)
                    {
                        ReplacedComponent& entry = record.components[index];
                        (isReplaced(*released[index]) ? entry.doomed : entry.kept) = std::move(released[index]);
                    }
                }
                else
                {
                    for (auto it = record.components.rbegin(); it != record.components.rend(); ++it)
                    {
                        it->doomed = level.ReleaseComponentForReplacement(*object, it->index);
                    }
                }
            }
        }
    }

    void ObjectReplacer::Extract(Level& level, const Predicate& isReplaced, ReplacementBatch& batch)
    {
        ExtractSubsystems(level, isReplaced, batch);
        ExtractEngineObjects(level, isReplaced, batch);
        ExtractObjects(level, [&](const Reflection::EngineObject& object) { return isReplaced(object.GetType()); }, batch);
    }

    void ObjectReplacer::ExtractReturned(Level& level, ReplacementBatch& batch)
    {
        ExtractObjects(level, HasReturned, batch);
    }

    void ObjectReplacer::DestroyExtracted(ReplacementBatch& batch)
    {
        for (ReplacedObject& record : batch.objects)
        {
            for (ReplacedComponent& entry : record.components)
            {
                Reflection::GameCall::Delete(std::move(entry.doomed));
            }
            Reflection::GameCall::Delete(std::move(record.oldBrain));
        }
        for (ReplacedEngineObject& record : batch.engineObjects)
        {
            Reflection::GameCall::Delete(std::move(record.old));
        }
        for (ReplacedEngineObject& record : batch.subsystems)
        {
            Reflection::GameCall::Delete(std::move(record.old));
        }
    }

    void ObjectReplacer::Restore(ReplacementBatch& batch)
    {
        Reflection::ReferenceRemap remap;
        std::unordered_set<Level*> levels;
        std::vector<PendingReferences> pending;
        for (ReplacedEngineObject& record : batch.engineObjects)
        {
            std::unique_ptr<Reflection::EngineObject> object = CreateEngineObject(record);
            remap[record.oldAddress] = object.get();
            pending.push_back({ object.get(), &record.references });
            record.level->InstallEngineObjectReplacement(std::move(object), record.index);
            levels.insert(record.level);
        }
        for (Level* level : levels)
        {
            level->RemoveEmptyEngineObjects();
        }

        std::vector<ReplacedObject>& records = batch.objects;
        std::stable_sort(records.begin(), records.end(), [](const ReplacedObject& a, const ReplacedObject& b) { return std::tie(a.depth, a.siblingIndex) < std::tie(b.depth, b.siblingIndex); });
        for (ReplacedObject& record : records)
        {
            Level& level = *record.level;
            if (record.replaceBrain)
            {
                std::unique_ptr<LevelObject> object = CreateObject(record);
                for (ReplacedComponent& entry : record.components)
                {
                    bool recreated = !entry.kept;
                    std::unique_ptr<LevelObjectComponent> component = entry.kept ? std::move(entry.kept) : CreateComponent(entry);
                    if (recreated)
                    {
                        remap[entry.oldAddress] = component.get();
                        pending.push_back({ component.get(), &entry.references });
                    }
                    Level::AttachComponent(*object, std::move(component));
                }
                remap[record.oldAddress] = object.get();
                remap[record.oldTransform] = &object->GetTransform();
                pending.push_back({ object.get(), &record.references });
                std::vector<LevelObject*> children;
                for (const Core::Guid& id : record.children)
                {
                    if (LevelObject* child = level.FindObject(id))
                    {
                        children.push_back(child);
                    }
                }
                LevelObject* parent = record.parentId.IsValid() ? level.FindObject(record.parentId) : nullptr;
                level.InstallReplacement(std::move(object), children, parent, parent ? parent->GetCollection() : record.collection, record.siblingIndex);
            }
            else if (LevelObject* object = level.FindObject(record.id))
            {
                for (ReplacedComponent& entry : record.components)
                {
                    std::unique_ptr<LevelObjectComponent> component = CreateComponent(entry);
                    remap[entry.oldAddress] = component.get();
                    pending.push_back({ component.get(), &entry.references });
                    level.InstallComponentReplacement(*object, std::move(component), entry.index);
                }
            }
            level.MarkHierarchyChanged();
            levels.insert(&level);
        }
        for (const auto& [level, order] : batch.objectOrder)
        {
            level->RestoreObjectOrder(order);
        }
        std::vector<LevelSubsystem*> subsystems;
        for (ReplacedEngineObject& record : batch.subsystems)
        {
            std::unique_ptr<LevelSubsystem> subsystem = CreateSubsystem(record);
            remap[record.oldAddress] = subsystem.get();
            levels.insert(record.level);
            if (subsystem)
            {
                pending.push_back({ subsystem.get(), &record.references });
                subsystems.push_back(subsystem.get());
                record.level->InstallSubsystemReplacement(std::move(subsystem), record.index);
            }
        }
        std::unordered_set<const Reflection::EngineObject*> restored;
        for (const PendingReferences& entry : pending)
        {
            if (entry.object)
            {
                Reflection::ReferenceCarrier carrier(Reflection::ReferenceCarrier::Mode::Restore, *entry.references, remap);
                Reflection::GameCall::Invoke(*entry.object, Reflection::GameCallback::CarryReferences, [&] { entry.object->CarryReferences(carrier); });
                restored.insert(entry.object);
            }
        }
        for (Level* level : levels)
        {
            level->RemapReferences(remap, restored);
        }
        for (LevelSubsystem* subsystem : subsystems)
        {
            subsystem->GetLevel()->NotifyAllComponentsAdded(*subsystem);
        }
        batch.objects.clear();
        batch.engineObjects.clear();
        batch.subsystems.clear();
        batch.objectOrder.clear();
    }
}
