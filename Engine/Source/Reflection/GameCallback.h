#pragma once

namespace DeimosForge::Reflection
{
    enum class GameCallback
    {
        Constructor,
        Initialize,
        GameLoad,
        GameStart,
        GameUpdate,
        GameUpdateFixed,
        GameUpdateLate,
        Enable,
        Disable,
        GameEnd,
        Destroy,
        CollisionEnter,
        CollisionExit,
        TriggerEnter,
        TriggerExit,
        PropertiesChanged,
        PropertyEdited,
        PropertyVisible,
        CarryReferences,
        Destructor,
        GameModeSetup,
        GameTestSetup,
        PlayableDestroyed,
        Possessed,
        Unpossessed,
        WidgetCreated,
        WidgetUpdate,
        WidgetClicked,
        WidgetValueChanged,
        WidgetDestroyed,
        StreamingFinished,
        Timer,
        PreFixedUpdate,
        ComponentAdded,
        ComponentRemoved,
        Count
    };

    const char* GameCallbackName(GameCallback callback);
    bool RunsAfterFailure(GameCallback callback);
    bool DisablesObjectOnFailure(GameCallback callback);
}
