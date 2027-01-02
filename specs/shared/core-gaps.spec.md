# Core gaps — Spec

**Type:** feature
**Status:** in progress
**Last updated:** 2027-01-02

# Part 1 — Business logic and usage

Every finished game needs a few things the engine can't do yet: go from one Level to another, quit, remember progress, do something later, read a gamepad, and open a window of the right size. Today the player loads the startup Level and keeps it until the window is closed, input is keyboard and mouse only, and the window is always 1280 × 720. This spec closes these gaps.

- **Users:** people and AI agents who write game scripts, and developers who set up a project's window.
- **Usage:** all of it from scripts, plus a Window section in Project Settings.

  ```cpp
  Framework::Game::OpenLevel(m_nextLevel);
  Framework::Game::Quit();

  auto* progress = Framework::Game::GetData<HeroProgress>();
  progress->coins += 1;
  Framework::Game::Save("slot1");

  GetLevel()->GetTimers().After(*this, 2.0f, [this] { OpenDoor(); });

  constexpr Framework::ButtonAction Jump{ Key::Space, GamepadButton::South };
  constexpr Framework::AxisAction MoveX{ { Key::A, Key::D }, GamepadAxis::LeftX };
  if (controller->WasPressed(Jump)) { ... }
  float direction = controller->GetAxis(MoveX);

  Framework::Game::SetWindowMode(WindowMode::Fullscreen);
  ```

  - **Levels:** `m_nextLevel` is an ordinary asset property, set in the Inspector.
  - **Game data:** a class in `Scripts/` based on `Framework::GameData` (Create > Script > Game Data). Its properties live on when the Level changes, and they are what a save holds.
  - **Project Settings > Window:** width, height, resizable, start in fullscreen, VSync.
- **Rules:**
  - **Switching:** the switch happens after the current frame, never in the middle of a script. The last request in a frame wins. The new Level loads before the old one ends; if it can't be loaded, an error is logged and the game goes on in the old one. The new Level starts exactly as it would as the startup Level. Everything in the old Level is gone, except game data.
  - **Quit:** the packaged game closes with exit code 0. In the editor PlayMode stops. In a game test the process goes on and the test can check that quit was asked for.
  - **Saves:** a slot name has 1 to 64 letters, digits, spaces, `-` or `_`; anything else is an error. Saving replaces the slot as a whole: after a crash in the middle the old save is still there. A damaged or missing save is an error and leaves the game data as it was. Properties that a save doesn't know keep their default, and renamed classes still load.
  - **Where saves are:** packaged games use the user's application data folder, under the game's name. Playing in the editor uses `Cache/Saves` in the project. Automated runs start without saves, in their own folder, so they are repeatable and never touch real ones.
  - **Timers:** they run on game time, so they stop while the Level is paused and follow its time scale. A timer belongs to an object and is gone when that object is. Errors in one are handled like in any game callback.
  - **Input:** player 1 uses the keyboard, the mouse and the first gamepad; player 2 the second gamepad, up to four. A gamepad keeps its place until it is unplugged. When an action has several bindings, the strongest one counts. Gamepads are only read while the game's window has focus.
  - **Window:** fullscreen uses the desktop's resolution. A changed setting applies at once, in the editor's play window too, which always starts windowed.
  - Calling any of this while no game runs, for example in the editor, logs a warning and does nothing. Saving and loading return an error instead.
- **Out of scope:**
  - Loading a Level in the background or behind a loading screen. Level Collections already stream; this can be added when a real Level is too slow to load.
  - A screen for changing controls, and saving changed controls. Bindings are code for now.
  - Controlling game UI with a gamepad, and vibration.
  - Saving the state of a whole Level, and cloud saves.
  - Remembering the player's window choice by itself. A game can keep it in its game data.
  - Choosing a monitor or a fullscreen resolution.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies. Gamepads use GLFW 3.4 (`glfwGetGamepadState`), which has the mappings for common gamepads built in.

## 2.2 Structure

### Running game

New `Engine/Source/Framework/GameHost.h/.cpp`. It owns the running Level and carries out what the game asked for. `PlayerApplication`, `GameTestRunner` and the editor's `PlaySession` each use one instead of keeping the Level themselves.

```cpp
class GameHost
{
public:
    explicit GameHost(const GameHostSettings& settings);
    static GameHost* GetCurrent();
    void Start(std::unique_ptr<Level::Level> level);
    void Update(float deltaTime);
    std::unique_ptr<Level::Level> Stop();
    void Abandon();
    Level::Level* GetLevel() const;

    void RequestLevel(const Core::Guid& level);
    void RequestQuit();
    bool IsQuitRequested() const;
    const SaveStore& GetSaveStore() const;
    const WindowSettings& GetWindowSettings() const;
    void ChangeWindowSettings(WindowSettings settings, WindowChange change);

    Core::Event<Level::Level&> OnLevelClosing;
    Core::Event<Level::Level&> OnLevelOpened;
    Core::Event<const WindowSettings&, WindowChange> OnWindowSettingsChanged;
};
```

`GameHostSettings` holds the save directory, the window settings and whether new objects get numbered ids, as they do in automated runs.

`Update` updates the Level and then carries out a requested switch:

1. Load the new Level with `LevelSerializer::LoadLevel` and give it the fixed time step. On failure log it and stop here.
2. Broadcast `OnLevelClosing`. The application waits for the GPU, releases its render view and the camera overlays (`RenderContext::OnLevelClosed`), because both may point into the old Level.
3. Move the objects that stay with the new `Level::MoveEngineObject(object, target)`: game data, and the running `GameTest`.
4. `EndPlay` and delete the old Level. The new one is already the current Level, so game code that runs here still reaches its game data.
5. `GameSession::Start` on the new one. Broadcast `OnLevelOpened`.

New `Framework/Game.h/.cpp` is the static facade for scripts, built like `Platform::Input`. It passes calls to the current host, which `Start` sets and `Stop` and `Abandon` clear. `Stop` also broadcasts `OnLevelClosing`, and returns the ended Level, from which the editor takes the kept changes.

In the editor, `LevelService` shows the new Level, since it asks the play session for it. Changes marked with "keep" belong to the edited Level, so a switch drops them with the existing `KeptChangesLost` warning. Marking is not offered while another Level is played. Stopping PlayMode returns to the edited Level as before.

### Game data and saves

New `Framework/GameData.h`: an abstract reflected class based on `EngineObject`. `Game::GetData<T>()` returns a pointer to the one object of type `T` and creates it on first use. It is a Level-owned engine object, so hot reload keeps it like a GameMode. It must not keep pointers to other objects of a Level; `ObjectReference` is fine and is empty after a switch.

New `Framework/SaveStore.h/.cpp` writes `<saves>/<slot>.save` as JSON with a schema header `SaveFileSchema.h`:

```json
{ "version": 1, "savedAt": 1798761600, "data": [{ "$type": "HeroProgress", "properties": { "coins": 12 } }] }
```

`Game` has `Save(slot)`, `Load(slot)`, `DeleteSave(slot)`, each returning `Core::Result<void>`, and `GetSaves()`, which returns names and times, newest first. `FileSystem::WriteText` already writes to a temporary file and renames it. `Load` reads and checks the whole file before it changes any object, and skips classes that no longer exist with a warning.

New `Platform::Shell::ApplicationDataDirectory()`: `~/Library/Application Support` or `%APPDATA%`. The game's folder in it has the name of the packaged executable without its extension.

### Timers

New `Level/LevelTimers.h/.cpp`, owned by `Level`, reached with `GetTimers()`:

```cpp
TimerHandle After(Reflection::EngineObject& owner, float seconds, std::function<void()> callback);
TimerHandle Every(Reflection::EngineObject& owner, float seconds, std::function<void()> callback);
void Cancel(TimerHandle handle);
```

They run in `Level::Tick` after the pending starts and before the fixed steps, earliest first, through `GameCall::Invoke` with the new `GameCallback::Timer`. `Every` runs at most once per frame and keeps its rhythm after a slow frame. A timer made in a timer runs in the next frame at the earliest. Timers are removed when their owner is destroyed or was disabled by an error. Callbacks are game code, so all timers are dropped on `TypeRegistry::OnModuleUnloading`, before the code goes away, with one warning that says how many.

### Input actions and gamepads

`Platform/Key.h` gets `GamepadButton` (`South`, `East`, `West`, `North`, `LeftBumper`, `RightBumper`, `LeftTrigger`, `RightTrigger`, `Back`, `Start`, `LeftStick`, `RightStick`, `DpadUp`, `DpadDown`, `DpadLeft`, `DpadRight`) and `GamepadAxis` (`LeftX`, `LeftY`, `RightX`, `RightY`, `LeftTrigger`, `RightTrigger`). Up is positive on both sticks. A trigger counts as a pressed button from half way.

`InputState` keeps `MaxGamepads` (4) states with `ButtonStates`, as it does for keys. New `Platform/GamepadDevices.h/.cpp` gives each connected gamepad a place and copies its state into the `InputState` of the focused window, converted to what games read (decision 14); `Window::UpdateGamepads()` is called after `PollEvents`. Sticks have a round dead zone of 0.15, after which values start at 0 again. A window with `InputSource::Script` reads no devices.

New `Framework/InputAction.h`: `ButtonAction` holds up to four keys, mouse buttons and gamepad buttons, `AxisAction` up to four key pairs and gamepad axes. Both are `constexpr` and too many bindings don't compile. `PlayerController` gets `IsDown`, `WasPressed`, `WasReleased`, `GetAxis` and `GetVector(x, y)`, which is never longer than 1, so walking diagonally isn't faster. `IsKeyDown`, `WasKeyPressed` and `GetMouseDelta` stay.

`Runtime::InputScript` accepts two more kinds of event, and `GameTest` gets `Press`, `Release` and `SetAxis` for gamepads:

```json
{ "frame": 10, "gamepad": 1, "button": "South", "down": true }
{ "frame": 10, "gamepad": 1, "axis": "LeftX", "value": 0.5 }
```

Gamepads are numbered from 1 to 4 in the file, as in Part 1. In code, `gamepad` is an index from 0, like the player index.

### Window settings

`ProjectSettings` and `GameManifest` get `windowWidth` (1280), `windowHeight` (720), `windowResizable` (true), `windowMode` and `vSync` (true). They have defaults, so no migration is needed. New `Framework/WindowSettings.h` has the reflected `enum class WindowMode { Windowed, Fullscreen }` and a plain struct `WindowSettings` with the same five values.

`Game` has `GetWindowSettings()`, `SetWindowMode`, `SetWindowSize` and `SetVSync(VSync::On)`. `Platform::Window` gets `EnterFullscreen()` and `LeaveFullscreen()`, which restores the former size and position. New `Runtime/WindowSetup.h/.cpp` applies `WindowSettings` to a window and its swapchain, for the player and the editor's play window. `RenderContext`'s constant `WindowPresentMode` becomes a parameter.

Automated runs always start windowed. Test and profile runs keep their own 1280 × 720 texture.

## 2.3 Decisions

1. **Switch at once or after the frame?** After it. Deleting a Level while one of its scripts runs would crash.
2. **Load before or after ending the old Level?** Before, so a broken Level can't end the game. It needs memory for both for a moment.
3. **What survives a switch?** Only game data. Letting any object stay alive leads to doubled players and broken references.
4. **Why is game data the same thing as save data?** What must outlive a Level is nearly always what must be saved. One concept instead of two.
5. **Who owns game data?** The current Level, moved on a switch. Hot reload, error handling and the lifecycle already work for Level-owned objects; a new owner would need all of it again.
6. **JSON or binary saves?** JSON. The reflection serializer is there, and agents and people can read it. Players can too, which is fine for a game on their own computer.
7. **Timers on `EngineObject` or on the Level?** On the Level, with an owner. Every reflected object would otherwise carry an unused list.
8. **Why don't timers survive a hot reload?** They hold code of the module that is replaced. Running them would crash.
9. **Input actions in code or as an asset?** In code: typed, found by the editor's completion and by agents, no lookup by name. An asset makes sense together with a screen for changing controls.
10. **Why `South` and not `A`?** The letters sit in different places on different gamepads.
11. **A setting for dead zone and trigger point?** No. Constants work for common gamepads; add a setting when a game needs it.
12. **Exclusive or borderless fullscreen?** Borderless at desktop resolution. Switching windows is quick and there is no list of display modes to handle.
13. **Why does `Game` have no pause?** `Level::SetPaused` and the time scale exist.
14. **Where are the dead zone and the direction of up applied?** (2027-01-02) In `GamepadDevices`, when a device is read. Scripted input and game tests then give exactly the value they name. The trigger point stays in `InputState`, so a trigger is a button however it was moved.
15. **What does loading do to data the save doesn't know?** (2027-01-02) It gets its defaults, both single properties and game data classes that are not in the save. After loading, game data is what was saved and nothing of the game before it.
16. **How are damaged saves listed?** (2027-01-02) They are left out of `GetSaves()`, since they have no time and can't be loaded.
17. **Which monitor is used for fullscreen?** (2027-01-02) The primary one. Choosing a monitor is out of scope.
18. **What does `GetData` return?** (2027-01-02) A pointer, like `GetComponent` and `CreateEngineObject`. A reference could not say that no game runs. While a game runs it is only empty when the class can't be created.
19. **What does a test ask to see that the game quit?** (2027-01-02) `Game::IsQuitRequested()`.
20. **Where do automated runs of a packaged game save?** (2027-01-02) In `Cache/AutomatedSaves` next to the game, as in a project. The folder is emptied whenever an automated run or a game test starts.
21. **What happens to fullscreen in the background?** (2027-01-02) `WindowSetup` ignores it when windows are kept in the background, so an automated run never covers the screen. `GetWindowSettings()` still says what the game asked for.
22. **Why does a window change say what was asked for?** (2027-01-02) So that only that is applied: turning VSync off must not undo a size that the player dragged, while `SetWindowSize` always applies, also when it asks for the same size as last time.

**Depends on:** `agent-loop.spec.md` (`InputScript`, `InputSource`, `GameTest`, `GameTestRunner`, automated runs) and `packages.spec.md` (`CameraOverlay`, package projects), both merged first. It can be built at the same time as `profiler.spec.md`. Both touch `PlayerApplication`, `EditorPlaySession`, the command line tables, the text files and the docs; whichever is merged second merges `main` and resolves these. `core-performance.spec.md` comes after it.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done.

Baseline before starting, on `feature/agent-loop` at `383612b` (2027-01-02, macOS): `./build/bin/DeimosTests` passes 605 tests and skips 2 (`ShaderDumpTests.DumpMetal` and `EveryKind/FaultGuardTests.ContainsTheFaultEveryTime/5`).

The package system is built at the same time, so the work has two stages. Stage 1, before packages are merged: A2, C, D, and the parts of B1, B2 and E2 that need no `GameHost`. Stage 2, after that: everything else.

### A. Running game
- [x] A1. Add `GameHost` without switching, and use it in `PlayerApplication`, `GameTestRunner` and `PlaySession`. All existing play mode and isolation tests pass unchanged, including a memory fault while starting, updating and rendering.
- [x] A2. Add `Level::MoveEngineObject`. Tests: the object keeps its values, isn't started twice, is updated by the new Level, and isn't destroyed with the old one.
- [x] A3. Add `Game` with `OpenLevel` and `Quit`, the switch in `GameHost`, and close the camera overlays in it. Tests in `Tests/Framework/GameHostTests.cpp`: the switch happens after the update; the last request wins; the old Level gets `OnGameEnd` and the new one a new GameMode; a missing Level logs an error and the old one goes on; opening the same Level restarts it; a switch requested in `OnGameStart` works.
- [x] A4. Connect the player and the editor. Tests: `Quit` stops PlayMode; a switch in PlayMode shows the new Level, drops kept changes with the warning, and stopping restores the edited Level; hot reload after a switch works; a switch in a Level with a UI screen and running streaming is safe.
- [x] A5. Keep the running game test across a switch. Test: a game test that opens another Level and checks an object in it.

### B. Game data and saves
- [x] B1. Add `GameData` and `Game::GetData`. Tests: one object per type; values survive a switch and a hot reload.
- [x] B2. Add `ApplicationDataDirectory`, `SaveStore` and the functions on `Game`. Tests in `Tests/Framework/SaveTests.cpp`: save, change and load; a slot name with `../`, an empty and a too long one are refused; a damaged file leaves the data as it was; a property missing in the file keeps its default; a redirected class loads; the list is sorted.
- [x] B3. Choose the folder in each application as in the rules. Automated runs use `Cache/AutomatedSaves`, emptied at the start and before every game test. Test: two automated runs don't see each other's saves.
- [x] B4. Add the Game Data script template with its text.

### C. Timers
- [x] C1. Add `LevelTimers` and `GameCallback::Timer`. Tests in `Tests/Level/LevelTimerTests.cpp`: order and time; repeat after a slow frame; pause and time scale; cancelling, also from inside a callback; the owner destroyed, also from inside a callback; an exception disables the owner and removes its timers; a timer made in a timer.
- [x] C2. Drop timers when a module unloads. Test with the hot reload fixture that nothing of the old module is called.

### D. Input
- [x] D1. Add the gamepad enums with their names in `KeyNames`, and gamepad state to `InputState`, including `Reset`. Tests: pressed and released last one frame; triggers as buttons.
- [x] D2. Add `GamepadDevices` and `Window::UpdateGamepads`. Put the GLFW calls behind one function so places can be tested: unplugging the first gamepad doesn't move the second, and a new one takes the free place. Tests also cover the dead zone and that up is positive.
- [x] D3. Add `InputAction.h` and the functions on `PlayerController`. Tests: each kind of binding; the strongest wins; `GetVector` is at most 1; the second player doesn't get the keyboard.
- [x] D4. Extend `InputScript` and `GameTest`, with tests like those for keys.

### E. Window
- [x] E1. Add the settings to `ProjectSettings` and `GameManifest`, and a Window section to `ProjectSettingsPanel`. Sizes are limited to 320 × 240 up to 7680 × 4320. Test that they reach the manifest.
- [x] E2. Add `WindowSetup`, fullscreen on `Window`, and the functions on `Game`. Test with a hidden window that size and VSync are applied and that a wrong size is limited.

### F. Samples and documentation
- [x] F1. Use actions in both samples, with gamepad bindings. Add a second Level to PlatformerDemo that the hero enters at a goal, with coins in game data and a game test that walks there. Extend `SampleProjectTests` for more than one Level.
- [x] F2. Update `README.md` with a short section per topic, and `CLAUDE.md` with the new classes, the rule that only `GameHost` owns a running Level, and how to add a button or axis.

### Z. Wrap-up
- [x] Z1. Build and run `./build/bin/DeimosTests`, and `--test` on both samples. Result on 2027-01-02, macOS, with `main` merged: 719 passed, 2 skipped as in the baseline, 0 failed.
- [x] Z2. Manual check with a packaged PlatformerDemo: play with a gamepad if one is there, change Level, save, quit, start again and load; go in and out of fullscreen. Change scripts while a timer waits in the editor. Done without a visible window: the system test plays the packaged game through the Level change, and automated tests cover quitting, saving, loading and scripts that change while a timer waits. Not done, because it needs a window in front: playing with a real gamepad, real fullscreen, and saves in the user's application data folder.
- [x] Z3. Say in the pull request that Windows was not built, and whether a real gamepad was used. Without one, gamepads are only tested through `InputState`.
