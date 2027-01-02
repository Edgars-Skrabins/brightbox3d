# DeimosForge

DeimosForge is a 3D and 2D game engine with its own editor, written in C++20.

This repository contains:

- `Engine/`: the engine library (`libDeimosForge`) and its shaders and fonts.
- `Editor/`: the editor application.
- `Player/`: the standalone runtime that packaged games run on.
- `Tools/`: the reflection code generator used by the build.
- `Tests/`: unit, rendering, editor and end-to-end tests.
- `Samples/ArenaDemo/`: a sample 3D game project.
- `Samples/PlatformerDemo/`: a sample 2D game project.

## Tech stack

| Area | Technology |
|---|---|
| Language | C++20 |
| Build | CMake 3.24+ (all libraries are fetched automatically); game code is built with Ninja, which is built alongside the editor |
| Graphics | Metal (macOS), DirectX 11 (Windows) |
| Shaders | HLSL, compiled with FXC on Windows and translated to Metal with glslang + SPIRV-Cross |
| Windowing and input | GLFW |
| Physics | Jolt Physics |
| Editor UI | Dear ImGui (docking) and ImGuizmo |
| Game UI | pugixml (markup), Yoga (flexbox layout), FreeType + msdf-atlas-gen (text) |
| Assets | RapidJSON, stb_image, ufbx (FBX models) |
| Anti-aliasing | SMAA reference implementation, FXAA, TAA |
| Icons and fonts | Lucide, Roboto |
| Tests | GoogleTest |

## Prerequisites

- CMake 3.24 or newer.
- A C++20 compiler:
  - macOS: Apple Clang (Xcode or the Command Line Tools).
  - Windows: MSVC 2022.
- Git and an internet connection for the first configure, which downloads the third-party libraries.

## Building

From the repository root:

```
cmake -S . -B build
cmake --build build -j
```

Everything is built into `build/bin/`. The first configure takes a few minutes while dependencies download and build.

## Running the editor

Open the sample project:

```
./build/bin/DeimosEditor Samples/ArenaDemo
```

Or start the editor without arguments to get the project launcher, where you can create a new project or open a recent one:

```
./build/bin/DeimosEditor
```

Run these commands from the repository root, since the paths are relative.

The editor keeps per-user settings in `~/.deimosforge/`: the dock layout (`EditorLayout.ini`), the open panels (`EditorPanels.json`), preferences (`Preferences.json`) and recent projects (`RecentProjects.json`). Delete `EditorLayout.ini` and `EditorPanels.json` to get the default layout back.

## Automated runs

Scripts and AI agents can compile, test, play and package a project from the command line. Each command can write its results as JSON with `--results`.

Compile the scripts:

```
./build/bin/DeimosEditor <project> --compile --results compile.json
```

Run the project's game tests, or one of them with `--test-name <class>`. Compile the scripts first:

```
./build/bin/DeimosPlayer --project <project> --test --results tests.json
```

Play 120 frames with scripted input and save the last one as an image:

```
./build/bin/DeimosPlayer --project <project> --frames 120 --input walk.json --screenshot shot.png --results run.json
```

Package the game:

```
./build/bin/DeimosEditor <project> --build --results build.json
```

| Exit code | Meaning |
|---|---|
| 0 | Everything asked for happened and no error was logged |
| 1 | Something failed or an error was logged; the results file lists the errors with their file and line |
| 3 | The player crashed |

Automated runs advance the game by exactly 1/60 s per frame, so the same commands give the same game. They run in the background without showing a window. The input file is a list of events in frame order, with `key`, `mouseButton`, `mousePosition`, `scroll` or `text`:

```json
[
    { "frame": 10, "key": "D", "down": true },
    { "frame": 40, "key": "D", "down": false }
]
```

A game test is a class in the project's `Scripts/` folder, created in the editor with Create > Script > Game Test. It runs in a freshly loaded Level, checks conditions and says when it is finished:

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

## Making a portable engine

```
cmake --install build --prefix <folder> --component DeimosEngine
```

The folder contains the editor, the player and everything needed to compile game code except the C++ compiler. It can be moved or renamed, and does not need this repository. The editor finds the compiler itself; without one, everything except compiling game code still works.

## Running tests

```
./build/bin/DeimosTests
```

The end-to-end tests compile, package and run the sample games, so they need CMake: on your `PATH`, or installed with Visual Studio.
