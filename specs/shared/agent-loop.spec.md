# Agent loop — Spec

**Type:** feature
**Status:** in progress
**Last updated:** 2027-01-02

# Part 1 — Business logic and usage

An AI agent or a script works on a game by changing files, running a command and reading the result. Today that result can't be trusted. Checked on 2027-01-01 with the current engine:

- `DeimosEditor <project> --play --frames 30` with a script that does not compile logs the compile errors, plays without the game code and exits with 0.
- `DeimosEditor <missing folder> --frames 2` logs "Could not open project" and exits with 0.
- `DeimosPlayer --project <project>` silently runs without game code when the scripts were never compiled, and runs the old code when they changed since the last compile.
- An exception in game code disables the object, is logged, and the run exits with 0.

This spec makes every automated run end with an exit code that is right, writes the details as JSON, lets a run be driven by scripted input, and lets a project hold game tests that check its own gameplay.

- **Users:** AI agents, scripts, and developers who run the same commands by hand.
- **Usage:**
  1. Check that the scripts compile: `DeimosEditor <project> --compile --results compile.json`.
  2. Run the project's game tests: `DeimosPlayer --project <project> --test --results tests.json`, or one of them with `--test-name HeroLandsTest`.
  3. Look at the game: `DeimosPlayer --project <project> --frames 120 --input walk.json --screenshot shot.png --results run.json`, or the same in the editor with `DeimosEditor <project> --play --frames 120 --input walk.json --play-screenshot shot.png`.
  4. Package it: `DeimosEditor <project> --build --results build.json`.
  - Exit code 0 means everything asked for happened and nothing was logged as an error. 1 means it did not. 3 means the player crashed.
  - A developer creates a game test like any other script: Create > Script > Game Test. It is a class in `Scripts/` that names a Level, presses keys, checks conditions and says when it is finished.
- **Rules:**
  - A run is **automated** when it has `--frames`, `--compile`, `--build` or `--test`. Only automated runs follow the rules below. A player closed by hand still exits with 0 whatever was logged.
  - An automated run fails when any error is logged during it, by the engine or by the game. This one rule covers compile errors, a project or Level that does not open, a failed build, a missing asset, an object named by `--select` that does not exist, a screenshot that could not be saved, and exceptions in game code.
  - Clearing the log or filling it past its limit never hides an error from the exit code.
  - Nothing is played, tested or built with game code that is missing, failed to compile or is older than the scripts.
  - Automated runs advance the game by exactly 1/60 s per frame, whatever the real time, so the same commands give the same game. Objects spawned during the game get the same ids in every run, since ids decide the order in which physics handles them.
  - An automated run never opens a visible window, takes focus or comes to the front, and neither does `DeimosTests`, so people can keep using the computer. Programs started by hand without automation flags behave as before.
  - With `--input`, the real keyboard, mouse and focus changes of the played window are ignored.
  - Each game test starts in a freshly loaded Level. A test passes when it finishes, every check held and no error was logged while it ran. A test that is not finished after its time limit fails.
  - After a memory fault the process can't be trusted, so the remaining tests are reported as not run and the exit code is 3.
  - `--test` in a project without game tests fails. A run that checked nothing must not look like a pass.
  - The results file is written at the start as failed and unfinished, and again at the end. A process that dies in between leaves a file that says so.
- **Out of scope:**
  - Running game tests inside the editor window: the command covers agents and people, and a panel can be added once someone needs it.
  - Gamepad input in the input file: the engine has no gamepad support yet. `core-gaps.spec.md` adds both.
  - Recording input to a file, and comparing screenshots: nothing here needs them.
  - Leaving game tests out of packaged games: they are small, never run there, and a second game module would double the compile and hot reload work.
  - Making asynchronous Level Collection loading take a fixed number of frames.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies. Uses `Core::CommandLine`, `Core::Log`, `Reflection`, `Level`, `Framework::GameSession`, RapidJSON through `Serialization/Json.h`, and GoogleTest for the engine's own tests.

## 2.2 Structure

**Command line**

| Program | New options | Meaning |
|---|---|---|
| Editor | `--compile` | Open the project, compile the scripts, exit |
| Editor | `--input <json>` | Scripted input for the played game, used with `--play` |
| Editor, Player | `--results <json>` | Write the run's results |
| Player | `--input <json>` | Scripted input |
| Player | `--test`, `--test-name <class>` | Run all game tests, or one (implies `--test`). Needs `--project` |

**Error count that can't be lost.** `Core::Log` (`Engine/Source/Core/Log.h/.cpp`) gets `static uint64_t TotalErrors()`, which only ever grows, and `static void SetListener(std::function<void(const LogEntry&)> listener)`, called for every entry, on the thread that logs it. Worker threads may log while it is being set or removed, so it is stored and copied under the log's mutex and called outside it. An entry can therefore still reach a listener just after it was removed. `Clear()` and the 10,000 entry limit touch neither.

**Results.** New `Engine/Source/Runtime/RunReport.h/.cpp`, one object owned by each application:

```cpp
class RunReport
{
public:
    explicit RunReport(std::filesystem::path path);
    void SetProject(const std::string& name, const std::filesystem::path& root);
    void CountFrame();
    void AddScreenshot(const std::filesystem::path& path);
    void AddTest(GameTestResult result);
    int Finish(int crashExitCode = 0);
};
```

It listens to the log from construction and keeps its lists and their mutex in a shared state that the listener holds a `std::shared_ptr` to. An entry that arrives while the report is being destroyed is written to that state and never to freed memory. It counts errors even when there is no path, so the exit code never depends on `--results`. `Finish` writes the file and returns the exit code. The JSON:

```json
{
    "version": 1,
    "engineVersion": "0.2.0",
    "program": "DeimosPlayer",
    "project": "ArenaDemo",
    "finished": true,
    "succeeded": false,
    "exitCode": 1,
    "frames": 120,
    "seconds": 2.4,
    "errors": [{ "message": "expected ';'", "category": "Compiler", "source": "Engine", "file": "Scripts/Hero.cpp", "line": 12 }],
    "warnings": [],
    "gameLog": [{ "message": "Hero landed", "level": "Info", "file": "Scripts/Hero.cpp", "line": 30 }],
    "omittedEntries": 0,
    "tests": [{ "name": "HeroLandsTest", "outcome": "Failed", "frames": 600, "failures": [{ "message": "Hero never landed", "file": "Scripts/HeroLandsTest.cpp", "line": 14 }] }],
    "screenshots": ["shot.png"]
}
```

Keys live in `Runtime/RunReportSchema.h`. Each of the three entry lists keeps at most 1,000 entries; the rest are counted in `omittedEntries`. `outcome` is the enum `GameTestOutcome { Passed, Failed, NotRun }`. Paths inside the project are written relative to it. `gameLog` holds every entry the game logged, errors and warnings included, in the order they came. `file` and `line` are left out when an entry has none. `program` comes from the new `FileSystem::ExecutablePath()`.

**Scripted input.** New `Engine/Source/Platform/KeyNames.h/.cpp` maps `Key` and `MouseButton` to and from their enum names. New `Engine/Source/Runtime/InputScript.h/.cpp` loads a file with `static Core::Result<InputScript> Load(path)` and applies one frame's events with `void Apply(int frame, Platform::InputState& input) const`. The file is a list, in frame order:

```json
[
    { "frame": 10, "key": "D", "down": true },
    { "frame": 40, "key": "D", "down": false },
    { "frame": 45, "mouseButton": "Left", "down": true },
    { "frame": 50, "mousePosition": [640, 360] },
    { "frame": 50, "scroll": [0, 1] },
    { "frame": 60, "text": "abc" }
]
```

Frame 1 is the first frame of the game. An unknown key name, an event with no action or frames out of order is an error that names the entry's position in the list. Events go through `InputState`'s existing setters right before `BeginFrame()`, so `Platform::Input`, `PlayerController` and the game UI (`UI::ScreenRenderer` reads the same `InputState`) all see them.

`Platform::Window` gets `void SetInputSource(InputSource source)` with `enum class InputSource { Devices, Script }`. With `Script`, the key, mouse, scroll, character and focus callbacks return before touching the state or broadcasting.

**Fixed frames.** `Runtime::FrameClock` takes `FrameTiming { RealTime, Fixed }`. With `Fixed`, `Tick()` returns `AutomatedDeltaTime` (1/60 s). The player and the editor use it for automated runs.

**Repeatable ids.** `Level::NumberNewObjects()` makes `Level::NewObjectId()` hash a counter of the Level instead of calling `Guid::Generate()`. `Level::CreateObject` and `LevelReader` take the ids of new objects from it. The player, `GameTestRunner` and `EditorPlaySession` call it before `GameSession::Start` in automated runs. Each game has its own Level, so numbering starts again with every game, and hot reload keeps both the counter and the ids.

**Background runs.** `Platform::Window::KeepInBackground()` is called in `main` of an automated run, and by `Tests/Common/BackgroundWindows.cpp` for `DeimosTests`. Every window then stays hidden, `Show` and `Focus` do nothing, and on macOS GLFW does not turn the process into a regular app (`GLFW_COCOA_MENUBAR`), so it has no Dock icon and is never activated. Hidden windows keep their swapchain, so frames and screenshots are the same.

**Scripts are current.** `HasSources` and `IsModuleCurrent` move from `Editor/Source/HotReload` to a new `Engine/Source/Runtime/GameSources.h/.cpp` (free functions in the namespace `Runtime::GameSources`), so the player can use them. `PlayerApplication::OpenProject` refuses a project whose scripts have no compiled module or are newer than it. A project without scripts is played without a game module, even when an old one is still there.

**Game tests.** New `Engine/Source/Framework/GameTest.h/.cpp`:

```cpp
DeimosClass(.category = Categories::Gameplay, .icon = Icon::FlaskConical, .abstract = true)
class GameTest : public Reflection::EngineObject
{
    DeimosBody()
public:
    virtual std::string GetLevelPath() const { return {}; }
    virtual float GetTimeLimit() const { return DefaultTimeLimit; }
    bool IsFinished() const;
    const std::vector<GameTestFailure>& GetFailures() const;

protected:
    void Expect(bool condition, const std::string& message, std::source_location location = std::source_location::current());
    void Finish();
    void Press(Platform::Key key);
    void Release(Platform::Key key);
    void Press(Platform::MouseButton button);
    void Release(Platform::MouseButton button);
    void MoveMouse(const Math::Vector2& position);
};
```

`GetLevelPath` is relative to `Assets/`; empty means the startup Level. Both virtual functions are called through `GameCall` as the callback `GameTestSetup`. The default time limit is 10 s of game time. The test is a Level-owned object made with `Level::CreateEngineObject`, like the GameMode, so it gets `OnGameStart` and `OnGameUpdate` after all Level Objects and its errors are contained by `GameCall`. Input it presses is seen by the game on the next frame. A project test reads like this:

```cpp
void HeroLandsTest::OnGameUpdate(float)
{
    auto* hero = GetLevel()->FindObjectOfType<PlatformerHero>();
    Expect(hero != nullptr, "The Level has no hero");
    if (!hero || hero->IsOnGround())
    {
        Finish();
    }
}
```

New `Player/Source/GameTestRunner.h/.cpp` finds the tests with `TypeRegistry::GetDerived(GameTest::StaticType())`, sorted by name, and for each one loads the Level, creates the test, calls `GameSession::Start`, runs frames until it is finished, out of time or has an error, ends play and adds a `GameTestResult` to the report.

`PlayerApplication::Run` is split into named steps so both loops share one frame: `AdvanceFrame` (poll, input script, `BeginFrame`, `Level::Update`) and `PresentFrame`. Test runs use the window only for input. They have no swapchain (`RenderContext::Create(nullptr, ...)`) and render into a 1280 × 720 texture, so they never wait for the display.

**Editor.** `StartupActions` marks every automated run as pending, so the frame count starts only after the first compile. Until then no frame counts towards `--frames`. After it: compile failed → an error says nothing was run and the editor closes; `--build` → build; `--play` → play. A run with `--compile` or `--build` and no `--frames` ends after one frame. `EditorApplication` owns the `RunReport`, and its exit code replaces `m_exitCode` and `ReportFailure()`.

Failures that are not logged today get an error: an unknown `--select` name, a screenshot that can't be written (`FrameCapture::SaveTexture`, `PlayerApplication::SaveScreenshot`), play mode that is not running on the last frame, `--compile`, `--build` or `--play` without a project, closing the window before the run is finished, and a startup Level that is set in the project but missing. That last one is an error only in automated runs; opening the project by hand still falls back to the first Level, now with a warning.

## 2.3 Decisions

1. **What decides the exit code?** Any logged error fails the run. One rule can't miss a case, while a list of checked failures is how today's false passes came about. Rejected: a check per failure.
2. **One exit code per cause?** No: 0, 1 and the existing 3 for a crash. The cause is in the JSON with its file and line; a table of codes would have to be kept in step with it.
3. **Do warnings fail a run?** No. They already mean "worked, but look at this".
4. **Who runs the game tests, the editor or the player?** The player. Tests then run in the same runtime as the shipped game, and no editor state can leak in. Compiling stays in the editor, as a separate command. Rejected: an editor command that compiles and starts the player, because it must merge two processes' results to save typing one command.
5. **How does the player avoid testing old code?** It refuses to run when the scripts are newer than the module. Compiling in the player would pull the toolchain code out of the editor.
6. **What is a game test?** A reflected C++ class in `Scripts/`. Agents already write that, hot reload and the script menu already handle it. Rejected: a test description in JSON, which would need its own little language for checks.
7. **Is a test one function or a running object?** A running object, because gameplay checks span many frames and the engine already runs objects every frame.
8. **How does a test name its Level?** By path, the way files are named on disk. Tests are code and have no Inspector to pick an asset in.
9. **Real time or fixed time?** Fixed 1/60 s in automated runs. It makes runs repeatable and lets them go faster than real time.
10. **Input by frame or by seconds?** By frame, since frames are fixed and `--frames` counts them too.
11. **Is the key name table reflected?** No. `Platform` may not depend on `Reflection`. A `switch` over the enum is enough, and the compiler warns when a key has no name.
12. **One process per test?** No. A fresh Level isolates tests, and a crash already stops the run with a clear result.
13. **Where does the report live?** In `Runtime`, the only engine module both applications use that may depend on the log, JSON and `Framework`.
14. **Where does an exception's file and line come from?** Before this spec only memory faults had one. The engine library replaces `__cxa_throw` on macOS, and adds a vectored exception handler on Windows, to record the stack of the last throw on each thread. `GameErrors` looks up the first frame inside the project's `Scripts/`, as it does for faults.
15. **Which options can't be combined?** `--test` with `--frames`, `--screenshot` or `--input`, since a test decides these itself. `--results` needs an automated run and the editor's `--input` needs `--play`. Each is an error, so no option is silently ignored. So is a `--frames` below 1: the run would never end, and nobody would see its hidden window.
16. **How does a failed game test set the exit code?** Each failure is logged as an error with its file and line, so the one rule of decision 1 still decides. The same message on the same line is recorded once, because checks run every frame.
17. **What does the editor return when it is closed by hand?** 0, or 1 when it could not start or the command line is invalid.
18. **How does an automated run stay out of the way?** Its windows are never shown. Rejected: a visible window without focus behind the others, because nothing in a run needs to be seen; screenshots come from the rendered frame.
19. **Why number the objects spawned in a game?** With random ids, ArenaDemo's crates fell differently in 3 of 9 runs of the same command. Only automated runs do it. In PlayMode started by hand, Keep Changes can save objects spawned in the game, and a saved numbered id would meet the same id in the next game. Rejected: seeding `Guid::Generate()`, because new assets would get the same ids in every run.

**Depends on:** nothing. This is the first of five specs (agent-loop, packages, profiler, core-gaps, core-performance); the others use `RunReport`, fixed frames and game tests. Build it alone, since it changes the startup code of both applications.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done.

Baseline before starting: 571 tests, 569 passed, 2 skipped (`ShaderDumpTests.DumpMetal`, `EveryKind/FaultGuardTests.ContainsTheFaultEveryTime/5`), on macOS with Metal.

### A. Results and exit codes
- [x] A1. Add `TotalErrors` and `SetListener` to `Core::Log`. Store and copy the listener under the log's mutex and call it outside, so a listener that logs can't deadlock. Tests in `Tests/Core/LogTests.cpp`: the total survives `Clear()` and more than 10,000 entries, the listener sees every entry, and several threads can log while the listener is set and removed.
- [x] A2. Add `Runtime/RunReportSchema.h` and `Runtime/RunReport.h/.cpp` as described in 2.2, with texts in `EngineText`. Tests in a new `Tests/Runtime/RunReportTests.cpp`: a file exists and says unfinished right after construction; a clean run returns 0; one logged error returns 1 and appears with file and line; a warning alone returns 0; entries over the limit are counted; a path that can't be written makes `Finish` return 1; destroying a report while other threads log is safe.

### B. Repeatable frames and input
- [x] B1. Add `FrameTiming` to `Runtime::FrameClock`. Test: `Fixed` returns exactly 1/60 s however long the frame took.
- [x] B2. Add `Platform/KeyNames.h/.cpp`. Test: every `Key` and `MouseButton` value goes to a name and back.
- [x] B3. Add `Runtime/InputScript.h/.cpp`. Tests in `Tests/Runtime/InputScriptTests.cpp`: each kind of event reaches an `InputState` on its frame; `WasKeyPressed` is true for one frame only; an unknown key, an empty event and frames out of order each give an error naming the entry.
- [x] B4. Add `InputSource` to `Platform::Window`. Test in `Tests/Platform/InputStateTests.cpp` or a new window test with a hidden window: with `Script`, a focus loss does not reset a held key. Move the callback bodies into named member functions so the test can call them.

### C. The player
- [x] C1. Move `HasSources` and `IsModuleCurrent` to `Runtime/GameSources.h/.cpp` and update `HotReload`, `GameBuilder` and their tests.
- [x] C2. In `PlayerApplication::OpenProject`, fail with an `EngineText` error when the scripts are not compiled or changed since. Keep the engine stamp check first, which `PortableEngineTests` relies on.
- [x] C3. Add `--results`, `--input`, `--test` and `--test-name` to `PlayerCommandLine.h`. `--test` without `--project` is an error.
- [x] C4. Give `PlayerApplication` a `RunReport`; split `Run` into the steps in 2.2; use fixed frames and the input script in automated runs; log an error when a screenshot can't be saved; write the report with exit code 3 in `CloseAfterFault`; never show an error dialog in an automated run.
- [x] C5. Tests in a new `Tests/System/AutomatedRunTests.cpp`, which create a project in a temp folder, compile it through the editor executable and run the player executable. Each checks the exit code and the JSON: a clean run gives 0; an exception in `OnGameUpdate` gives 1 with the script's file and line; a memory fault gives 3; a missing startup Level gives 1; scripts never compiled, and scripts changed after compiling, each give 1; an input file moves an object by the same distance in two runs.

### D. Game tests
- [x] D1. Add `Framework/GameTest.h/.cpp`. Tests in `Tests/Framework/GameTestTests.cpp`: a failed `Expect` records message, file and line; `Finish` ends it; pressed keys reach the next frame's input.
- [x] D2. Add `Player/Source/GameTestRunner.h/.cpp` and connect it to `--test` and `--test-name`, with the texture target.
- [x] D3. Add `ScriptTemplate::GameTest` with `GameTest.h.in` and `GameTest.cpp.in` in `Editor/Content/ScriptTemplates/`, its `EditorText` entry, and its row in `Scripts/ScriptTemplate.cpp`. Extend the existing script template tests to cover it.
- [x] D4. Extend `AutomatedRunTests` with a project that has a passing, a failing, a never finishing and a throwing test: four results with the right outcomes, exit code 1. Also check: `--test-name` runs one; an unknown name gives 1; a project without tests gives 1; a memory fault marks the remaining tests `NotRun` and gives 3; the second test sees a freshly loaded Level.
- [x] D5. Add one game test to each sample: `ArenaWalkTest` (holding W moves the player) and `HeroLandsTest`. Make `PlatformerHero::IsOnGround` public for it. Run them with `--test` in `SampleProjectTests` after the sample is compiled.

### E. The editor
- [x] E1. Add `--compile`, `--results` and `--input` to `EditorCommandLine.h`. Give `EditorApplication` a `RunReport` and remove `m_exitCode`, `FailedExitCode` and `ReportFailure()`. An invalid command line still returns 1.
- [x] E2. Change `StartupActions` as described in 2.2. Use fixed frames in automated runs.
- [x] E3. Apply the input script in `EditorPlaySession::Tick`, counting frames from the start of play, and set the play window's input source.
- [x] E4. Add the missing errors listed at the end of 2.2, in `EditorText`.
- [x] E5. Extend `AutomatedRunTests`: `--play --frames` with a broken script gives 1 and never logs "PlayMode started"; a missing project gives 1; an unknown `--select` gives 1; an exception while playing gives 1; `--compile` gives 0 for good scripts, and 1 with file and line for bad ones; `--build` keeps its results. Keep `PortableEngineTests` passing unchanged.

### F. Documentation
- [x] F1. Add "Automated runs" to `README.md`: the four commands from Part 1, the exit codes and a short game test.
- [x] F2. Update the automation flags, the repository layout where it changed, and the workflow rules in `CLAUDE.md`, and add `RunReport`, `InputScript`, `GameSources` and `GameTest` to its tables.

### G. Repeatable ids and background runs
- [x] G1. Add `Window::KeepInBackground` and use it in both applications and in `DeimosTests`. Test: a window that is shown and focused in the background stays hidden and unfocused. Check that the frontmost app does not change during runs of the editor, the player and the tests.
- [x] G2. Add `Level::NumberNewObjects` and `NewObjectId`, and use them in automated runs. Test: two games give their spawned objects the same ids, and no id twice in one game. Check that repeated runs of ArenaDemo give the same screenshot.

### Z. Wrap-up
- [x] Z1. Build and run `./build/bin/DeimosTests`. Everything passes, with only the two known skips.
- [x] Z2. Manual check on a copy of each sample: run the four commands from Part 1, break a script and run them again, and read each JSON file. Look at the screenshot from the `--input` run.
- [x] Z3. Say in the pull request that Windows was not built or run. The new code has no platform branches except what `Window` already has.
