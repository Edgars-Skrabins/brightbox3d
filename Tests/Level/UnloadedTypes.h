#pragma once

#include "Level/LevelSerializer.h"
#include "Level/ObjectReplacer.h"
#include "Reflection/TypeRegistry.h"

#include <initializer_list>

namespace DeimosForge::Tests
{
    class UnloadedTypes
    {
    public:
        explicit UnloadedTypes(std::initializer_list<const Reflection::TypeInfo*> types)
        {
            for (const Reflection::TypeInfo* type : types)
            {
                Reflection::TypeRegistry::Unregister(*type);
            }
            Level::LevelObjectLibrary::Get().Clear();
        }

        ~UnloadedTypes()
        {
            Reflection::TypeRegistry::SetRegistered(m_registered);
            Level::LevelObjectLibrary::Get().Clear();
        }

        UnloadedTypes(const UnloadedTypes&) = delete;
        UnloadedTypes& operator=(const UnloadedTypes&) = delete;

        void ReturnTo(Level::Level& level)
        {
            Reflection::TypeRegistry::SetRegistered(m_registered);
            Level::LevelObjectLibrary::Get().Clear();
            Level::ReplacementBatch batch;
            Level::ObjectReplacer::ExtractReturned(level, batch);
            Level::ObjectReplacer::DestroyExtracted(batch);
            Level::ObjectReplacer::Restore(batch);
        }

    private:
        Reflection::RegisteredTypes m_registered = Reflection::TypeRegistry::GetRegistered();
    };
}
