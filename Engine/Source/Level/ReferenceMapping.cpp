#include "Level/ReferenceMapping.h"

#include "Level/Level.h"
#include "Level/MissingData.h"
#include "Reflection/GameCall.h"
#include "Serialization/ObjectSerializer.h"

#include <functional>

namespace DeimosForge::Level
{
    using Reflection::EngineObject;
    using Reflection::PropertyInfo;
    using Reflection::PropertyKind;

    namespace
    {
        bool HoldsReferences(const PropertyInfo& property)
        {
            const Reflection::ValueDescriptor& value = property.value.kind == PropertyKind::Array ? property.element : property.value;
            return value.kind == PropertyKind::ObjectReference;
        }

        std::vector<Core::Guid> ReadReferences(const PropertyInfo& property, const EngineObject& object)
        {
            const void* value = property.GetValuePointer(&object);
            if (property.value.kind != PropertyKind::Array)
            {
                return { *static_cast<const Core::Guid*>(value) };
            }
            std::vector<Core::Guid> references;
            for (size_t i = 0; i < property.array.size(value); ++i)
            {
                references.push_back(*static_cast<const Core::Guid*>(property.array.constElement(value, i)));
            }
            return references;
        }

        void WriteReferences(const PropertyInfo& property, EngineObject& object, const std::vector<Core::Guid>& references)
        {
            void* value = property.GetValuePointer(&object);
            if (property.value.kind != PropertyKind::Array)
            {
                *static_cast<Core::Guid*>(value) = references.front();
                return;
            }
            property.array.resize(value, references.size());
            for (size_t i = 0; i < references.size(); ++i)
            {
                *static_cast<Core::Guid*>(property.array.element(value, i)) = references[i];
            }
        }

        Core::Guid ToSourceReference(const Core::Guid& reference, const LevelObject& owner, const LevelObject* linkRoot)
        {
            const LevelObject* referenced = linkRoot && owner.GetLevel() ? owner.GetLevel()->FindObject(reference) : nullptr;
            return referenced && LevelObjectLinking::IsInSameLink(*referenced, *linkRoot) ? referenced->GetLink().sourceId : reference;
        }

        Core::Guid ResolveReference(const Core::Guid& reference, const LevelObjectLinking::SourceIndex& targets)
        {
            auto target = targets.find(reference);
            return target == targets.end() ? reference : target->second->GetId();
        }

        std::vector<Core::Guid> ReadSourceReferences(const PropertyInfo& property, const EngineObject& object, const LevelObject& owner)
        {
            std::vector<Core::Guid> references = ReadReferences(property, object);
            const LevelObject* linkRoot = owner.GetLinkRoot();
            for (Core::Guid& reference : references)
            {
                reference = ToSourceReference(reference, owner, linkRoot);
            }
            return references;
        }

        void ResolveReferences(std::vector<Core::Guid>& references, const LevelObjectLinking::SourceIndex& targets)
        {
            for (Core::Guid& reference : references)
            {
                reference = ResolveReference(reference, targets);
            }
        }

        void MapReferences(Serialization::JsonValue& value, Serialization::JsonAllocator& allocator, const std::function<Core::Guid(const Core::Guid&)>& map)
        {
            if (value.IsString())
            {
                Core::Guid reference = Core::Guid::Parse(value.GetString());
                if (Core::Guid mapped = map(reference); mapped != reference)
                {
                    value = Serialization::MakeString(mapped.ToString(), allocator);
                }
            }
            else if (value.IsArray())
            {
                for (Serialization::JsonValue& element : value.GetArray())
                {
                    MapReferences(element, allocator, map);
                }
            }
            else if (value.IsObject())
            {
                for (auto it = value.MemberBegin(); it != value.MemberEnd(); ++it)
                {
                    MapReferences(it->value, allocator, map);
                }
            }
        }

        void RemapMissingData(LevelObject& object, LevelObjectComponent* component, const LevelObjectLinking::SourceIndex& targets)
        {
            if (MissingData::IsMissing(object, component))
            {
                Serialization::JsonDocument properties = MissingData::Read(object, component);
                MapReferences(properties, properties.GetAllocator(), [&](const Core::Guid& reference) { return ResolveReference(reference, targets); });
                MissingData::Write(object, component, properties);
            }
        }

        void RemapProperties(EngineObject& object, const LevelObjectLinking::SourceIndex& targets)
        {
            for (const PropertyInfo* property : object.GetType().GetAllProperties())
            {
                if (HoldsReferences(*property))
                {
                    std::vector<Core::Guid> references = ReadReferences(*property, object);
                    ResolveReferences(references, targets);
                    WriteReferences(*property, object, references);
                }
            }
        }
    }

    void ReferenceMapping::Remap(LevelObject& root, const LevelObjectLinking::SourceIndex& targets)
    {
        RemapProperties(root, targets);
        RemapMissingData(root, nullptr, targets);
        for (const auto& component : root.GetComponents())
        {
            RemapProperties(*component, targets);
            RemapMissingData(root, component.get(), targets);
        }
        for (LevelObject* child : root.GetChildren())
        {
            Remap(*child, targets);
        }
    }

    bool ReferenceMapping::ValuesEqual(const PropertyInfo& property, const EngineObject& a, const LevelObject& ownerA, const EngineObject& b, const LevelObject& ownerB)
    {
        if (!HoldsReferences(property))
        {
            return Serialization::PropertyValuesEqual(property, a, b);
        }
        return ReadSourceReferences(property, a, ownerA) == ReadSourceReferences(property, b, ownerB);
    }

    Serialization::JsonDocument ReferenceMapping::ReadSourceMissingData(const LevelObject& owner, const LevelObjectComponent* component)
    {
        Serialization::JsonDocument properties = MissingData::Read(owner, component);
        const LevelObject* linkRoot = owner.GetLinkRoot();
        MapReferences(properties, properties.GetAllocator(), [&](const Core::Guid& reference) { return ToSourceReference(reference, owner, linkRoot); });
        return properties;
    }

    void ReferenceMapping::CopyValue(const PropertyInfo& property, const EngineObject& from, const LevelObject& fromOwner, EngineObject& to, const LevelObjectLinking::SourceIndex& targets)
    {
        if (!HoldsReferences(property))
        {
            Serialization::CopyPropertyValue(property, from, to);
            return;
        }
        std::vector<Core::Guid> references = ReadSourceReferences(property, from, fromOwner);
        ResolveReferences(references, targets);
        WriteReferences(property, to, references);
        Reflection::GameCall::Run(to, Reflection::GameCallback::PropertiesChanged);
    }
}
