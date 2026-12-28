# BrightBox3D

BrightBox3D is a 3D and 2D game engine with its own editor, written in C++20.

This repository contains:

- `Engine/`: the engine library (`libBrightBox3D`) and its shaders and fonts.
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
  - Windows: MSVC 2022. The Windows build has not been tested yet.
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
./build/bin/BrightEditor Samples/ArenaDemo
```

Or start the editor without arguments to get the project launcher, where you can create a new project or open a recent one:

```
./build/bin/BrightEditor
```

Run these commands from the repository root, since the paths are relative.

The editor keeps per-user settings in `~/.brightbox3d/`: the dock layout (`EditorLayout.ini`), the open panels (`EditorPanels.json`), preferences (`Preferences.json`) and recent projects (`RecentProjects.json`). Delete `EditorLayout.ini` and `EditorPanels.json` to get the default layout back.

## Making a portable engine

```
cmake --install build --prefix <folder> --component BrightEngine
```

The folder contains the editor, the player and everything needed to compile game code except the C++ compiler. It can be moved or renamed, and does not need this repository. The editor finds the compiler itself; without one, everything except compiling game code still works.

## Publishing a release

1. Set `EngineVersion` in `Engine/Source/Core/EngineInfo.h` and push it.
2. Push the matching tag, for example `v0.2.0`.
3. GitHub builds, tests and packages the engine, then creates a **draft** release. Check it and publish it on the releases page.

A tag that does not match `EngineVersion` fails. To try the build without a release, run the Release workflow by hand on the Actions page.

## Running tests

```
./build/bin/BrightTests
```

The end-to-end tests compile, package and run the sample games, so they need CMake: on your `PATH`, or installed with Visual Studio.
