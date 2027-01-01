#pragma once

#include "Level/LevelObjectLinking.h"
#include "Reflection/TypeInfo.h"

namespace DeimosForge::Level
{
    class LevelObject;
}

namespace DeimosForge::Level::ReferenceMapping
{
    void Remap(LevelObject& root, const LevelObjectLinking::SourceIndex& targets);
    bool ValuesEqual(const Reflection::PropertyInfo& property, const Reflection::EngineObject& a, const LevelObject& ownerA, const Reflection::EngineObject& b, const LevelObject& ownerB);
    void CopyValue(const Reflection::PropertyInfo& property, const Reflection::EngineObject& from, const LevelObject& fromOwner, Reflection::EngineObject& to, const LevelObjectLinking::SourceIndex& targets);
}
