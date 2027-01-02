#pragma once

#include "Core/FaultGuard.h"
#include "Reflection/EngineObject.h"
#include "Reflection/GameCallback.h"
#include "Reflection/GameErrors.h"

#include <memory>
#include <type_traits>

namespace DeimosForge::Reflection
{
    class GameCall
    {
    public:
        static bool Run(EngineObject& object, GameCallback callback);
        static bool RunUpdate(EngineObject& object, GameCallback callback, float deltaTime);
        static bool RunContact(EngineObject& object, GameCallback callback, const Physics::CollisionInfo& collision);
        static void Delete(std::unique_ptr<EngineObject> object);
        static EngineObject* Create(const TypeInfo& type, TypeInfo::Factory factory);

        template <typename Function>
        static bool Invoke(EngineObject& object, GameCallback callback, Function&& function)
        {
            using Target = std::remove_reference_t<Function>;
            return InvokeStep(object, callback, [](void* context) { (*static_cast<Target*>(context))(); }, const_cast<void*>(static_cast<const void*>(std::addressof(function))));
        }

        static void ReportStepFault(const Core::Fault& fault);

    private:
        using Step = void (*)(void*);

        static void CallUpdate(EngineObject& object, GameCallback callback, float deltaTime);
        static bool InvokeStep(EngineObject& object, GameCallback callback, Step step, void* context);
        static bool InvokeCatching(EngineObject& object, GameCallback callback, Step step, void* context);
        static void Fail(EngineObject& object, GameCallback callback, const std::string& message);
    };
}
