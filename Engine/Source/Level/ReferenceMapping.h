#pragma once

#include "Level/LevelObjectLinking.h"
#include "Reflection/TypeInfo.h"
#include "Serialization/Json.h"

namespace DeimosForge::Level
{
    class LevelObject;
    class LevelObjectComponent;
}

namespace DeimosForge::Level::ReferenceMapping
{
    void Remap(LevelObject& root, const LevelObjectLinking::SourceIndex& targets);
    bool ValuesEqual(const Reflection::PropertyInfo& property, const Reflection::EngineObject& a, const LevelObject& ownerA, const Reflection::EngineObject& b, const LevelObject& ownerB);
    Serialization::JsonDocument ReadSourceMissingData(const LevelObject& owner, const LevelObjectComponent* component);
    void CopyValue(const Reflection::PropertyInfo& property, const Reflection::EngineObject& from, const LevelObject& fromOwner, Reflection::EngineObject& to, const LevelObjectLinking::SourceIndex& targets);
}
