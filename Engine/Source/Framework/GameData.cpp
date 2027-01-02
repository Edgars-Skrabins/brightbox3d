#include "Framework/GameData.h"

#include "Level/Level.h"

namespace DeimosForge::Framework
{
    GameData* GameData::GetOrCreate(Level::Level& level, const Reflection::TypeInfo& type)
    {
        for (const auto& object : level.GetEngineObjects())
        {
            if (&object->GetType() == &type && !object->IsPendingDestroy())
            {
                return Reflection::Cast<GameData>(object.get());
            }
        }
        return Reflection::Cast<GameData>(level.CreateEngineObject(type));
    }
}
