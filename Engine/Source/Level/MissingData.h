#pragma once

#include "Serialization/Json.h"

#include <string>

namespace DeimosForge::Level
{
    class LevelObject;
    class LevelObjectComponent;
}

namespace DeimosForge::Level::MissingData
{
    bool IsMissing(const LevelObject& object, const LevelObjectComponent* component);
    Serialization::JsonDocument Read(const LevelObject& object, const LevelObjectComponent* component);
    void Write(LevelObject& object, LevelObjectComponent* component, const Serialization::JsonValue& properties);
}
