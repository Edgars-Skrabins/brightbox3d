#include "Level/MissingData.h"

#include "Level/LevelFileSchema.h"
#include "Level/LevelObject.h"
#include "Level/MissingComponent.h"

namespace DeimosForge::Level
{
    bool MissingData::IsMissing(const LevelObject& object, const LevelObjectComponent* component)
    {
        if (component)
        {
            return component->IsA<MissingComponent>();
        }
        return !object.GetMissingTypeName().empty() && object.GetMissingTypeName() != LevelFileSchema::MissingLevelObjectType;
    }

    Serialization::JsonDocument MissingData::Read(const LevelObject& object, const LevelObjectComponent* component)
    {
        const auto* missing = Reflection::Cast<MissingComponent>(component);
        Serialization::JsonDocument document;
        if (!Serialization::ParseJson(missing ? missing->GetData() : object.GetMissingTypeData(), document) || !document.IsObject())
        {
            document.SetObject();
        }
        return document;
    }

    void MissingData::Write(LevelObject& object, LevelObjectComponent* component, const Serialization::JsonValue& properties)
    {
        std::string data = Serialization::WriteJson(properties, Serialization::JsonFormat::Compact);
        if (auto* missing = Reflection::Cast<MissingComponent>(component))
        {
            missing->SetMissing(missing->GetMissingTypeName(), data);
        }
        else
        {
            object.SetMissingType(object.GetMissingTypeName(), data);
        }
    }
}
