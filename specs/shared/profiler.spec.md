# Profiler and benchmarks — Spec

**Type:** feature
**Status:** in progress
**Last updated:** 2027-01-02

# Part 1 — Business logic and usage

Nobody can see today where a frame's time goes. The editor's status bar counts draw calls, and that is all. This spec adds a profiler that shows what the CPU and the GPU spend their time on, and a small set of benchmark scenes with budgets, so a change that makes the engine slower, hungrier or bigger is noticed.

- **Users:** game developers looking for what slows their game, AI agents and scripts that measure a change, and people working on the engine.
- **Usage:**
  - **Command line:** `DeimosPlayer --project <project> --frames 600 --profile profile.json` runs the game without a visible window and as fast as it can, and writes the result. `--level Levels/Boss.level` picks another Level than the startup one. It also works without `--profile`, for example to take a screenshot of a Level.
  - **Editor:** the Profiler panel (Window > New Profiler). Record starts and stops it. The top shows a graph of the last 300 frames with CPU and GPU time. A click on a frame stops recording and selects it. Below are a tree of what the CPU did in that frame, with time, own time and number of calls, and a table of GPU passes. Before the first recording the panel says to press Record.
  - **Scripts:** a game can measure its own code:

    ```cpp
    constexpr Core::ProfileMarker FindPath{ "FindPath" };

    void Enemy::Think()
    {
        Core::ProfileScope scope(FindPath);
    }
    ```

  - **Benchmarks:** `DEIMOS_RUN_BENCHMARKS=1 ./build/bin/DeimosTests --gtest_filter='BenchmarkTests.*'` runs every benchmark and compares it with its budget.
- **Rules:**
  - The profiler does nothing until it is asked to record. A scope then costs one check.
  - Every kind of object and component with an update shows up under its own name, so a slow script is found without adding anything to it. Kinds without an update don't, and are counted in the group that calls them.
  - No time is dropped silently. What could not be measured is missing from the result or marked as such, never shown as 0.
  - `--profile` leaves out the first 60 frames, in which assets load and shaders compile. It needs `--frames` with more than 60.
  - Time budgets are only checked on the machine they were set on. On any other machine the benchmarks run and print their numbers, and the test says it did not compare them.
  - Size budgets are always checked by a normal `DeimosTests` run.
- **Out of scope:**
  - Export for other tools, flame graphs, and profiling a game on another device. The JSON and the tree answer the questions this spec is about.
  - Counting single memory allocations. Total memory is enough for budgets.
  - Making anything faster. That is `core-performance.spec.md`, which uses these benchmarks.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies. GPU times use `MTLCounterSampleBuffer` on macOS and timestamp queries on Windows. Checked on 2027-01-01 on an Apple M3 Pro: sampling at the start and end of a render pass is supported, sampling per draw is not. A pass for which the GPU returns no time is left out. A pass without draws usually has a time, because loading and storing its targets is work too (corrected on 2027-01-02).

## 2.2 Structure

### Recording

New `Engine/Source/Core/Profiler.h/.cpp`:

| Type | Job |
|---|---|
| `ProfileMarker` | `{ const char* name; }`, a `constexpr` value. Each module keeps its own in `<Module>/ProfileMarkers.h` |
| `ProfileScope` | Measures from construction to destruction |
| `Profiler` | `IsRecording()` (one relaxed atomic read), `EndFrame()`, `Flush()`, `NameThread(name)`, `GetOpenScope()` and `SetOpenScope(...)` for `FaultGuard`, `BeginGpuFrame()`, `AddGpuFrame(...)` |
| `ProfileRecorder` | Recording is on while at least one exists. It gets each finished `ProfileFrame` through a callback on the main thread |
| `ProfileFrame` | Frame number, CPU and GPU milliseconds, wait for the GPU, a tree of `ProfileNode` (name, thread, total, own, calls, children) and a list of GPU passes |

Each thread adds its scopes straight to a tree of its own, without a lock. A scope with the same name and parent as an earlier one is added to that node, so the tree grows with the number of different scopes and not with the number of calls. Names are copied when a node is made, so a game module can be unloaded. When the outermost scope of a thread ends, its tree is merged into the shared one under a mutex, and `EndFrame` on the main thread takes that. `FaultGuard` remembers the open scope before it runs a step and restores it after a memory fault. The scopes the fault skipped are missing from the frame and break nothing.

Scopes go into: `Level::Update` and its parts (starts, timers, fixed steps, updates, late updates, destroying), `Physics.Step` and `Physics.Sync`, `Renderer.Render` with `Renderer.Collect` and each render pass in it, render features and camera overlays (each returns its marker from `GetMarker()`), `AssetDatabase` load and cook, `LevelStreaming`, and the waits for the GPU and the display (`Wait for GPU`: the frame semaphore and the next drawable on Metal, `Present` on DX11), which are not counted as CPU time. `GameCall::RunUpdate` adds a scope with the object's type name, which gives a time per kind of object and component. It does so only for types that override the update: generated code tells `TypeInfo::UsesCallback(GameCallback)` which ones those are. `EditorPlaySession::Tick` has its own scope, so the played game is one branch of the editor's tree.

### GPU

`Device::BeginFrame` asks `Profiler::IsRecording()`. If so, each `BeginRenderPass` gets a start and end time under its `debugName`, and the finished frame goes to `Profiler::AddGpuFrame` with its frame number.

- **Metal:** one sample buffer per frame in flight for up to 256 passes, sampled at the start and end of the vertex stage and of the fragment stage, read in the command buffer's completed handler. A pass's time is the sum of both stages. The frame's time is `GPUEndTime - GPUStartTime`. Where the device doesn't support sampling, only the frame's time is given.
- **DX11:** a pair of timestamp queries per pass and one disjoint query per frame, read without waiting once the results are there. A disjoint frame has no GPU time.

GPU results arrive a few frames late. A `ProfileFrame` is delivered when they are there, or without them after `MaxGpuDelay` (8) frames. Passes with the same name are added up. Apple GPUs work on passes at the same time, so their times can add up to more than the frame; the panel and the README say so.

### Memory

`Platform::ProcessMemory()` (`Platform/ProcessMemory.h`, Mach `phys_footprint` or Windows `PrivateUsage`) and `RHI::Device::GetMemoryUsage()` (`currentAllocatedSize`, or `IDXGIAdapter3::QueryVideoMemoryInfo`).

### Command line

`PlayerCommandLine.h` gets `--profile <json>` and `--level <path>` (relative to `Assets/`, only with `--project`). A profile run is an automated run as defined by `agent-loop.spec.md`: fixed 1/60 s steps, exit codes and `--results` work as there. Like a test run, it renders at 1280 × 720 into a texture without a swapchain. A hidden window would not do: measured, its frames are held to 120 per second even with `PresentMode::Immediate`.

New `Engine/Source/Runtime/ProfileReport.h/.cpp` collects frames and writes:

```json
{
    "version": 1,
    "engineVersion": "0.3.0",
    "machine": { "device": "Metal (Apple M3 Pro)", "cores": 12 },
    "buildType": "RelWithDebInfo",
    "level": "Levels/MovingMeshes.level",
    "frames": 540,
    "cpu": { "mean": 4.1, "median": 4.0, "p95": 4.6, "max": 9.2 },
    "gpu": { "mean": 2.2, "median": 2.2, "p95": 2.4, "max": 2.9 },
    "waitForGpu": { "mean": 0.1, "median": 0.0, "p95": 0.4, "max": 1.1 },
    "scopes": [{ "path": "Level.Update/Updates/Enemy", "thread": "Main", "calls": 200, "mean": 0.8, "median": 0.8, "p95": 0.9, "max": 1.4, "ownMean": 0.3 }],
    "gpuPasses": [{ "name": "GBuffer", "mean": 0.7, "median": 0.7, "p95": 0.8, "max": 0.9 }],
    "statistics": { "drawCalls": 9610, "visibleObjects": 5000 },
    "memory": { "process": 182000000, "processPeak": 190000000, "gpu": 96000000 },
    "worstFrame": { "frame": 212, "cpu": 9.2, "scopes": [{ "path": "Level.Update/Updates/Enemy", "milliseconds": 5.1 }] }
}
```

All times are milliseconds per frame. `cpu` is the frame without `waitForGpu`. `statistics` holds the medians of every `RenderStatistics` counter. `scopes` is sorted by mean time, longest first, so the answer is at the top. `calls` is the mean per frame. A scope that a frame doesn't have counts as 0 in that frame; `gpu` and `gpuPasses` cover only the frames with a GPU time. `worstFrame` names its 10 longest scopes. A missing GPU time leaves its key out.

### Editor panel

`EditorWindow::Profiler` (appended to the enum, id `Profiler`), `Editor/Source/Panels/Profiler/ProfilerPanel.h/.cpp` with the parts `FrameGraph.h/.cpp` and `ProfileTree.h/.cpp`, and the command `NewProfiler`. Each panel has its own `ProfileRecorder` and history of 300 frames, created when recording starts and dropped when it is closed.

### Benchmarks

A new project `Samples/Benchmarks` with the packages Physics and Sprites. Each Level holds a camera, a light and one object with a `BenchmarkSpawner` component (`BenchmarkKind kind`, `int count`), which fills the Level in `OnGameStart` at fixed positions.

| Level | Contents | Known cost today |
|---|---|---|
| `IdleObjects` | 50,000 objects with a component that overrides nothing | update 5.5 ms |
| `StaticMeshes` | 5,000 cubes and spheres, shadow-casting light | drawing 3.9 ms |
| `MovingMeshes` | the same, all moving every frame | drawing 6.2 ms |
| `PhysicsBodies` | 2,000 falling boxes | physics 1.3 ms |
| `Sprites` | 10,000 animated sprites | not measured |

The costs are CPU medians from a test program on 2027-01-01 (Apple M3 Pro, 12 cores, 1280 × 720) before the package split. They show the order of size to expect, not budgets.

`Samples/Benchmarks/Budgets.json`:

```json
{
    "machine": { "device": "Metal (Apple M3 Pro)", "cores": 12 },
    "buildType": "RelWithDebInfo",
    "benchmarks": [{ "level": "MovingMeshes", "cpu": 8.0, "gpu": 3.0, "processMemory": 250000000, "gpuMemory": 130000000 }],
    "packageSizes": [{ "platform": "macOS", "buildType": "RelWithDebInfo", "emptyGame": 9000000, "fullGame": 14000000, "packages": { "Physics": 2000000, "UI": 2500000, "Sprites": 300000, "Tilemaps": 200000 } }]
}
```

New `Tests/System/BenchmarkTests.cpp` compiles the project, runs each Level three times through the player with 360 frames and compares the run with the middle CPU median. Budgets are set to the measured value plus 25%. The numbers above only show the form.

New `Tests/System/PackageSizeTests.cpp` runs in every normal test run, so it packages only two games: an empty one and one with all packages. Tilemaps is a feature of Sprites with a library of its own, so it has its own size. The size of each package is its library plus its content folder, read from the full game. All sizes are compared with their budget, which is the measured size plus 5%. A platform or build type without an entry is skipped with a message.

## 2.3 Decisions

1. **Own profiler or a library such as Tracy?** Own. The command line and agents need small summaries as JSON, and Tracy brings its own viewer and protocol.
2. **Compile the scopes out of shipped games?** No. An unused scope costs one check, and one build of the engine serves the editor and the games.
3. **How are threads' measurements collected?** In one tree per thread, merged when its outermost scope ends. A list of every single scope, as built first, held 300,000 entries per frame in `IdleObjects`. (Changed on 2027-01-02)
4. **A scope per object or per type?** One per call, merged by type name, and none for an update the type doesn't override. Reading the clock twice takes about 30 ns, more than an empty call itself: for the 300,000 empty calls of `IdleObjects` that would add 10 ms to an update of 5.5 ms. The cost of calling them is the own time of `Updates`, `Fixed Steps` and `Late Updates`. (Changed on 2027-01-02)
5. **How is nesting found?** Each thread knows its open scope, and a new one becomes its child. A memory fault jumps out of scopes without ending them, so `FaultGuard` restores the open scope. (Changed on 2027-01-02)
6. **Can the editor write a profile file?** No. The editor's own work would be in it. The player measures the real game.
7. **Separate file or part of `--results`?** Separate. One says whether the run worked, the other is a measurement, often of many runs.
8. **Where is the profiler's GPU switch?** There is none; the device asks the profiler. Two switches could disagree.
9. **Why a percentage over the measured value as budget?** 25% is above what the same benchmark differs between runs and catches real slowdowns. Sizes don't vary, so 5% is enough.
10. **Why are benchmarks tests and not their own program?** They need the same helpers, and `DeimosTests` is the command everybody runs.
11. **Why not part of every test run?** They are only right on a quiet machine, and take about 35 seconds.
12. **What does a click in the graph, a new recording and closing do?** A click stops the recording and selects the frame, a new recording starts an empty history, and closing the panel stops its recording. The first recorded frame can be a partial one, because recording starts in the middle of it. (2027-01-02)
13. **Which options exclude `--profile` and `--level`?** `--test`, because every game test names its own Level. (2027-01-02)
14. **What if the GPU draws more than one frame per loop, as in the editor?** Their times are added up. If one of them is missing, the frame has no GPU time. (2027-01-02)
15. **Why are the two stages of a pass timed separately on Metal?** From the start of the vertex stage to the end of the fragment stage, a pass also counts the time it waits for other passes. In ArenaDemo that gave bloom 13 ms in a frame of 1.9 ms; the stages alone give 0.13 ms. (2027-01-02)
16. **How is the graph scaled?** To its longest frame, but at least 16.7 ms and at most four times the median, so one loading frame doesn't flatten the others. Longer bars are cut off at the top; the tooltip has their time. (2027-01-02)

**Depends on:** `agent-loop.spec.md` (automated runs, `RunReport`, `InputScript`, the texture target of test runs) and `packages.spec.md` (package projects, render features, camera overlays, sizes), both merged first. It can be built at the same time as `core-gaps.spec.md`. Both touch `PlayerApplication`, `EditorPlaySession`, the command line tables, the text files and the docs; whichever is merged second merges `main` and resolves these. `core-performance.spec.md` needs this one.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done.

Baseline: 607 tests, 605 passed, 2 skipped (`ShaderDumpTests.DumpMetal`, `EveryKind/FaultGuardTests.ContainsTheFaultEveryTime/5`), on macOS with Metal. It is the finished `agent-loop` branch, counted from the full run after blocks A to D (631 tests, 629 passed, the same 2 skipped) without the tests added here.

### A. CPU recording
- [x] A1. Add `Core/Profiler.h/.cpp`. Tests in `Tests/Core/ProfilerTests.cpp`: nothing is recorded without a recorder; nested scopes give the right tree and own times; repeated children are merged and counted; scopes of a second thread appear under its name; a marker name whose memory is changed after `EndFrame` is unchanged in the frame; two recorders both get the frame, and recording stops with the last one.
- [x] A2. Add the scopes listed in 2.2 and a `ProfileMarkers.h` per module. Call `EndFrame` once per loop in the player and the editor. Test: updating a Level with two kinds of objects that have an update gives one node per type with the right number of calls, and none for a component without an update.
- [x] A3. Test that a memory fault inside a scope leaves the next frame's tree correct (next to `GameIsolationTests`).

### B. GPU times
- [x] B1. Add GPU frames to `Profiler`, delivered late and matched by number. Test with made-up results: in time, late, and never.
- [x] B2. Implement Metal. Tests in `Tests/RHI/GpuTimingTests.cpp`: a frame with two passes that draw gives both names with times above 0; ~~a pass without draws has no time~~ (it has one, see 2.1); more than 256 passes don't crash; nothing is sampled while not recording.
- [x] B3. Implement DX11 to match.

### C. Command line
- [x] C1. Add `ProcessMemory` and `GetMemoryUsage` for both platforms. Test: process memory grows after touching 64 MB, GPU memory after creating a large texture.
- [x] C2. Add `Runtime/ProfileReport.h/.cpp` and its schema. Tests in `Tests/Runtime/ProfileReportTests.cpp` with made-up frames: mean, median, p95 and max are right; the first 60 frames are left out; scopes are sorted; a missing GPU time leaves the key out.
- [x] C3. Add `--profile` and `--level` to the player. `--profile` without `--frames`, or with 60 or less, and `--level` without `--project` are errors.
- [x] C4. Extend `Tests/System/AutomatedRunTests.cpp`: a profile run exits with 0 and its file holds the project's own component by name; a Level that doesn't exist gives 1; an error in game code still gives 1.

### D. Editor panel
- [x] D1. Add the window, command, menu entry and texts for the Profiler panel. Update the lists in `PanelHost`, `PanelLayoutFile`, `DockTabButtons` and `MainMenu`.
- [x] D2. Add the frame graph with recording, pausing and selecting. Colors are `EditorColor` entries, sizes `EditorMetric` entries.
- [x] D3. Add the CPU tree and the GPU pass table.
- [x] D4. Extend the panel tests: two panels record independently, and closing the last one stops recording. Check with `--add-panel Profiler --play --frames 120 --screenshot`. The panel opens recording when added by `--add-panel`, so the screenshot has content.

### E. Benchmarks and budgets
- [x] E1. Create `Samples/Benchmarks` with the spawner and five Levels.
- [x] E2. Add `Budgets.json` and `BenchmarkTests`. Measure on the reference machine with nothing else running, and set the budgets. Test the comparison itself with made-up numbers: under and over budget, and another machine.
- [x] E3. Add `PackageSizeTests` with its two games, measure and set the sizes of both games and of each package. Write down how long the test takes.
- [x] E4. Write the first results as a table into this spec. They are the "before" values of `core-performance.spec.md`.

Results on 2027-01-02 (Apple M3 Pro, 12 cores, RelWithDebInfo, 1280 × 720, nothing else running). Each is the run with the middle CPU median of three, and the higher of two such measurements, which differed by less than 2% on the CPU and 6% on the GPU. Five more runs after merging `core-gaps` and later fixes gave the same numbers within 5%. With another build running at the same time, `IdleObjects` took 9.5 ms, so a quiet machine matters. CPU and GPU are medians, `Level.Update` and `Renderer.Render` means, in milliseconds; memory is in MB.

| Level | CPU | `Level.Update` | `Renderer.Render` | GPU | Process memory | GPU memory |
|---|---|---|---|---|---|---|
| `IdleObjects` | 5.95 | 4.53 | 1.05 | 1.55 | 368 | 171 |
| `StaticMeshes` | 4.06 | 0.25 | 3.77 | 3.01 | 478 | 171 |
| `MovingMeshes` | 6.71 | 0.65 | 5.98 | 4.64 | 593 | 171 |
| `PhysicsBodies` | 5.82 | 2.79 (`Physics.Step` 1.84) | 2.85 | 2.82 | 373 | 171 |
| `Sprites` | 3.89 | 1.42 | 2.43 | 0.39 | 333 | 171 |

Measured sizes in bytes: empty game 9,806,867, game with all packages 14,689,149, Physics 2,112,248, UI 2,223,120, Sprites 302,063, Tilemaps 244,584. `PackageSizeTests` takes less than 0.1 seconds, because its games have no scripts to compile.

### F. Documentation
- [x] F1. Update `README.md`: profiling from the command line and the editor, measuring own code, running the benchmarks, what overlapping GPU passes mean.
- [x] F2. Update `CLAUDE.md`: new files and sample, the scope rule for new systems, the benchmark command, and when to change a budget (only on purpose, with the reason in the commit).

### Z. Wrap-up
- [x] Z1. Build, run `./build/bin/DeimosTests`, then the benchmarks.
- [x] Z2. Measure the profiler itself: `StaticMeshes` with the scopes removed locally, with them but not recording, and recording. Not recording must be within 1% of removed. Write the numbers here.
  - Measured on 2027-01-02 as the median CPU time of updating and drawing a frame, and then the median of seven runs, with the three kinds taking turns:

    | Level | Scopes removed | Not recording | Recording |
    |---|---|---|---|
    | `StaticMeshes` | 3.90 ms | 3.90 ms (+0.1%) | 3.96 ms (+1.5%) |
    | `IdleObjects` | 5.12 ms | 5.52 ms (+8%) | 5.82 ms (+14%) |

  - The 0.4 ms in `IdleObjects` is the check in each of its 300,000 empty update calls, a little over 1 ns per call. `core-performance.spec.md` stops making those calls.
- [x] Z3. Manual check: record ArenaDemo while playing in the editor, click a slow frame, reload a script while recording.
  - Done in a hidden editor and checked with a screenshot, including the reload. Clicking a frame was not checked, because it needs a visible window.
- [x] Z4. Say in the pull request that Windows was not built and that DX11 GPU times and memory are untested.
