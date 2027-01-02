#include "Reflection/GameCallback.h"

#include <array>
#include <cstddef>

namespace DeimosForge::Reflection
{
    namespace
    {
        constexpr std::array<const char*, static_cast<size_t>(GameCallback::Count)> CallbackNames = {
            "Constructor",
            "OnInitialize",
            "OnGameLoad",
            "OnGameStart",
            "OnGameUpdate",
            "OnGameUpdateFixed",
            "OnGameUpdateLate",
            "OnEnable",
            "OnDisable",
            "OnGameEnd",
            "OnDestroy",
            "OnCollisionEnter",
            "OnCollisionExit",
            "OnTriggerEnter",
            "OnTriggerExit",
            "OnPropertiesChanged",
            "OnPropertyEdited",
            "IsPropertyVisible",
            "CarryReferences",
            "Destructor",
            "GameMode setup",
            "GameTest setup",
            "OnPlayableDestroyed",
            "OnPossessed",
            "OnUnpossessed",
            "OnCreated",
            "OnUpdate",
            "OnClicked",
            "OnValueChanged",
            "OnDestroyed",
            "LoadAsync callback",
            "Timer callback",
            "OnPreFixedUpdate",
            "OnComponentAdded",
            "OnComponentRemoved"
        };
    }

    const char* GameCallbackName(GameCallback callback)
    {
        return callback == GameCallback::Count ? "" : CallbackNames[static_cast<size_t>(callback)];
    }

    bool RunsAfterFailure(GameCallback callback)
    {
        switch (callback)
        {
        case GameCallback::Initialize:
        case GameCallback::GameEnd:
        case GameCallback::Destroy:
        case GameCallback::PropertiesChanged:
        case GameCallback::PropertyEdited:
        case GameCallback::PropertyVisible:
        case GameCallback::CarryReferences:
        case GameCallback::WidgetDestroyed:
        case GameCallback::ComponentRemoved:
            return true;
        default:
            return false;
        }
    }

    bool DisablesObjectOnFailure(GameCallback callback)
    {
        return callback != GameCallback::StreamingFinished;
    }
}
