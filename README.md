# DeimosForge

DeimosForge is a 3D and 2D game engine with its own editor, written in C++20.

This repository contains:

- `Engine/`: the engine library (`libDeimosForge`) and its shaders.
- `Packages/`: the parts of the engine a project adds when it needs them: physics, game UI, and sprites with tilemaps.
- `Editor/`: the editor application.
- `Player/`: the standalone runtime that packaged games run on.
- `Tools/`: the reflection code generator used by the build.
- `Tests/`: unit, rendering, editor and end-to-end tests.
- `Samples/ArenaDemo/`: a sample 3D game project.
- `Samples/PlatformerDemo/`: a sample 2D game project.
- `Samples/Benchmarks/`: Levels that measure how fast the engine is, with their budgets.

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

## Packages

A new 3D project starts with the engine core only, and a new 2D project with sprites. Add more in the editor under Project Settings > Packages, or from the command line:

```
./build/bin/DeimosEditor <project> --list-packages
./build/bin/DeimosEditor <project> --add-package Physics
./build/bin/DeimosEditor <project> --remove-package Physics
```

| Address | Adds |
|---|---|
| `UI` | A package of the engine: `Physics`, `UI` or `Sprites` |
| `Sprites/Tilemaps` | A feature of a package |
| `../Shared/Dialogue` | A package in a folder, relative to the project |
| `https://example.com/quests.git#v1.0` | A package in a Git repository, at a tag, branch or commit |

A packaged game contains only the packages its project uses.

`Packages.json` in the project lists its packages. Keep it in version control. Git packages are recorded with their exact commit and downloaded again when they are missing:

```json
{
    "version": 1,
    "packages": [
        { "name": "Sprites", "source": "Engine", "features": ["Tilemaps"] },
        { "name": "Dialogue", "source": "Folder", "path": "../Shared/Dialogue", "version": "1.2.0" }
    ]
}
```

`Package.json` describes a package of your own. Its code goes in `Source/`, and the code of a feature in `Features/<Feature>/Source/`:

```json
{
    "name": "Dialogue",
    "version": "1.2.0",
    "engine": "0.3",
    "description": "Talking characters",
    "dependencies": [{ "name": "UI" }],
    "features": [{ "name": "Voices", "description": "Spoken lines" }]
}
```

Packages from a folder or Git are compiled into the game, so only add code you trust.

A project made with an older engine version is upgraded when you open it in the editor, or with `--upgrade`. The upgrade keeps a backup next to the project and adds every engine package.

## Writing games

Scripts reach the running game through `Framework::Game`. `Samples/PlatformerDemo` uses most of what follows.

### Levels

```cpp
Framework::Game::OpenLevel(m_nextLevel);
Framework::Game::Quit();
```

`m_nextLevel` is an `Assets::AssetReference<Level::LevelAsset>` property, set in the Inspector. The Level changes after the current frame. If the new one can't be loaded, the game goes on in the old one and an error is logged.

### Game data and saves

Only game data stays when the Level changes. It is a class in `Scripts/`, created with Create > Script > Game Data, and its properties are also what a save holds:

```cpp
Framework::Game::GetData<HeroProgress>()->coins += 1;
Core::Result<void> saved = Framework::Game::Save("slot1");
Core::Result<void> loaded = Framework::Game::Load("slot1");
```

`GetSaves()` lists the saves, newest first, and `DeleteSave` removes one. A packaged game keeps them in the user's application data folder (`~/Library/Application Support` or `%APPDATA%`) under the name of its executable. Playing in the editor uses `Cache/Saves` in the project. Automated runs always start without saves.

### Timers

```cpp
GetLevel()->GetTimers().After(*this, 2.0f, [this] { OpenDoor(); });
GetLevel()->GetTimers().Every(*this, 0.5f, [this] { Blink(); });
```

Timers follow the Level's pause and time scale, and end with the object they belong to. Changing scripts while the game runs drops them.

### Input

An action has up to four bindings, and the strongest one counts:

```cpp
constexpr Framework::ButtonAction Jump{ Key::Space, GamepadButton::South };
constexpr Framework::AxisAction MoveX{ { Key::A, Key::D }, GamepadAxis::LeftX };

if (controller->WasPressed(Jump)) { ... }
float direction = controller->GetAxis(MoveX);
```

The first player has the keyboard, the mouse and the first gamepad; the others have a gamepad each, up to four.

### Window

Project Settings > Window sets the size, whether it can be resized, fullscreen and VSync. Scripts change it with `SetWindowSize`, `SetWindowMode` and `SetVSync`.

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

Automated runs advance the game by exactly 1/60 s per frame, so the same commands give the same game. They run in the background without showing a window. The input file is a list of events in frame order, with `key`, `mouseButton`, `mousePosition`, `scroll` or `text`, or for a gamepad from 1 to 4 `button` or `axis`:

```json
[
    { "frame": 10, "key": "D", "down": true },
    { "frame": 40, "key": "D", "down": false },
    { "frame": 50, "gamepad": 1, "button": "South", "down": true },
    { "frame": 50, "gamepad": 1, "axis": "LeftX", "value": 0.5 }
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

## Profiling

See where the time of a frame goes, on the CPU and on the GPU. In the editor, open Window > New Profiler, press Record and play the game. Click a frame in the graph to see what it did.

From the command line, the player measures a game without showing a window and as fast as it runs. The first 60 frames are left out, because assets load in them:

```
./build/bin/DeimosPlayer --project <project> --frames 600 --profile profile.json
```

Add `--level Levels/Boss.level` to measure another Level than the startup one. The file lists the times in milliseconds per frame, longest first, and the memory the game uses.

Every kind of object and component that has an update is listed by name. Measure a part of your own code with a scope:

```cpp
#include "Core/Profiler.h"

constexpr DeimosForge::Core::ProfileMarker FindPath{ "FindPath" };

void Enemy::Think()
{
    DeimosForge::Core::ProfileScope scope(FindPath);
}
```

Some GPUs, such as Apple's, work on several passes at the same time. The times of the passes can then add up to more than the GPU time of the frame.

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

The benchmarks are left out of a normal run. They take about a minute and need a computer that is doing nothing else:

```
DEIMOS_RUN_BENCHMARKS=1 ./build/bin/DeimosTests --gtest_filter='BenchmarkTests.*'
```

They compare times and memory with `Samples/Benchmarks/Budgets.json` on the computer the budgets were set on, and only print them on any other.
