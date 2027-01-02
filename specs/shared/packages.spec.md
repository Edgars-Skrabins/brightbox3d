# Packages — Spec

**Type:** feature
**Status:** in progress
**Last updated:** 2027-01-02

# Part 1 — Business logic and usage

Today every game carries the whole engine: physics, game UI and 2D are all linked into the one `DeimosForge` library. An empty project packaged on 2027-01-01 (macOS, RelWithDebInfo) is 13.2 MB, of which 13.0 MB is that library.

This spec splits the engine into a small core and packages that a project adds. The core holds objects, Levels, assets, input, windowing and the renderer. Game UI, physics and 2D become packages. A package a project doesn't add is not compiled into its scripts, not loaded by its game and not shipped with it. Teams can also write their own packages and share them from a folder or a Git repository.

- **Users:** game developers and AI agents who choose what a game is made of, and teams that share code between projects.
- **Usage:**
  - **Editor:** Project Settings has a Packages section. It lists the engine's packages with a checkbox each, their optional features below them, and the added folder and Git packages with version, source and a Remove button. "Add package" takes a folder, or a Git address and a tag, branch or commit. A change closes and reopens the project, asking about unsaved changes first, and compiles the scripts again. Errors are shown in the section and logged.
  - **Command line:**
    - `DeimosEditor <project> --list-packages`
    - `DeimosEditor <project> --add-package Physics`
    - `DeimosEditor <project> --add-package Sprites/Tilemaps` (a feature of a package)
    - `DeimosEditor <project> --add-package ../Shared/Dialogue`
    - `DeimosEditor <project> --add-package "https://example.com/quests.git#v2.0.1"`
    - `DeimosEditor <project> --remove-package Physics`
    - `DeimosEditor <project> --upgrade` upgrades an older project, which until now needed the editor window.
  - These are automated runs: they exit with 0 or 1 and fill a `packages` list in `--results`.
  - A folder is given relative to the project, as it is stored in `Packages.json`. A Git address always ends in `#` and a tag, branch or commit. The editor takes the same text in one field.
  - **New projects** start with what they need to run: a 3D project with no packages, a 2D project with Sprites.
  - **Existing projects** are upgraded from 0.2 to 0.3 and get all engine packages, so they work as before. The upgrade makes a backup, as always.
- **Engine packages:**

| Package | Feature | Contents | Brings |
|---|---|---|---|
| Physics | | Colliders, rigidbodies, queries, contacts | Jolt |
| UI | | Screens, widgets, style sheets, fonts | Yoga, pugixml, FreeType, msdf-atlas-gen |
| Sprites | | Sprite sheets, renderers, animation, sorting layers | |
| Sprites | Tilemaps | Tile sets and tilemaps | |

- **Rules:**
  - Everything a project uses is listed in `Packages.json` in its root, including packages that came in as a dependency of another. A package that isn't listed isn't there, in the editor as well as in the game.
  - Each package is recorded with its exact version. Engine packages have the version of the engine, which the project already records. Git packages are recorded with the exact commit, so everybody on a team gets the same code. Folder packages are whatever the folder holds; the editor warns when its version differs from the recorded one.
  - Adding a package also adds the packages it needs. Adding one that is already there changes its version or source.
  - Two packages that need different major versions of the same package can't be added together, and the message names both.
  - Removing a package that another one needs is refused, and the message names which.
  - Removing a package never deletes data from Levels or assets. Components from a missing package stay in the files as missing components and work again when the package is back. The log names the package they belong to.
  - Opening a project whose Git packages aren't downloaded yet downloads them. Without a connection the project still opens, an error names the package, and scripts don't compile until it is there.
  - Package and feature names hold only letters, digits and `_`, and start with a letter. Anything else is an error that names the file.
  - Folder and Git packages contain C++ that is compiled and run like the project's own scripts. Only add packages you trust.
- **Out of scope:**
  - Assets, shaders, new asset types and editor panels inside folder and Git packages. They carry game code only. Each of these needs its own design (several asset roots, editor plug-ins), and nothing in this spec uses them.
  - A package website, search or accounts: folders and Git cover sharing in a team.
  - Version ranges and automatic choice of versions.
  - Splitting the renderer further (shadows, post processing). `core-performance.spec.md` measures first what it costs.
  - Removing the editor's own tools for a package. The editor is a tool, not a shipped game; it hides what the project doesn't use.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new libraries. Git packages need a `git` program on the machine, which is only looked for when a project has one.

## 2.2 Structure

### Folders and libraries

```
Packages/
  Physics/Package.json   Source/Physics/...
  UI/Package.json        Source/UI/...        Content/Shaders/UI.hlsl   Content/Fonts/Roboto-Medium.ttf
  Sprites/Package.json   Source/Sprites/...   Content/Shaders/Sprite.hlsl
                         Features/Tilemaps/Source/Tilemaps/...
```

- `Engine/Source/Physics` and `Engine/Source/UI` move there unchanged, so their include paths and namespaces stay.
- From `Engine/Source/Rendering`, `Sprite*` and `SortingLayers.*` become the module `Sprites` (`DeimosForge::Sprites`), and `Tile*` becomes the module `Tilemaps` (`DeimosForge::Tilemaps`).
- Each module becomes its own shared library: `DeimosPhysics`, `DeimosUI`, `DeimosSprites`, `DeimosTilemaps`, compiled with `DEIMOS_MODULE_NAME` set to that name, so `TypeInfo::GetModuleName()` tells which package a class is from.
- New `cmake/DeimosPackages.cmake` has one function, `deimos_add_engine_package(<module> LIBRARIES <third-party>)`, called for each package in `Packages/CMakeLists.txt`. It takes the source folder and the packages it needs from `ModuleDependencies.cmake`. The compile options it shares with the module loop in `Engine/CMakeLists.txt` are in `cmake/DeimosModule.cmake`, and `EnginePackage.cmake` installs the packages with the engine. `cmake/ModuleDependencies.cmake` lists the package modules and what they may include; the check covers their folders. Core modules may not include a package.
- The editor and `DeimosTests` link all four. `DeimosPlayer` links only `DeimosForge`.

### Package files

`Package.json` in the root of a package:

```json
{
    "name": "Quests",
    "version": "2.0.1",
    "engine": "0.3",
    "description": "Quest log and objectives",
    "dependencies": [
        { "name": "UI" },
        { "name": "Dialogue", "version": "1.2.0", "url": "https://example.com/dialogue.git", "revision": "v1.2.0" }
    ],
    "features": [
        { "name": "Journal", "description": "Journal screen", "dependencies": [] }
    ]
}
```

A package has its code in `Source/`. A feature is a folder `Features/<Name>/Source/`, compiled only when it is on. Engine packages leave out `version` and `engine`.

`Packages.json` in the root of a project:

```json
{
    "version": 1,
    "packages": [
        { "name": "Physics", "source": "Engine" },
        { "name": "Sprites", "source": "Engine", "features": ["Tilemaps"] },
        { "name": "Dialogue", "source": "Folder", "path": "../Shared/Dialogue", "version": "1.2.0" },
        { "name": "Quests", "source": "Git", "url": "https://example.com/quests.git", "commit": "9c1f0c6b0f3c5f5e8f7a1d2b3c4d5e6f70819203", "version": "2.0.1" }
    ]
}
```

Both files can come from someone else, and names become folder paths (`Cache/Packages/<Name>`, `Features/<Name>`, `PackageContent/<Package>`). `PackageManifest` and `ProjectPackages` therefore check every package, feature and dependency name while reading, before any path is built from it, and refuse the whole file if one is wrong.

New files in `Engine/Source/Runtime/`:

| File | Job |
|---|---|
| `PackageSchema.h/.cpp` | Keys and file names of both files, and the checks of names, versions and lists that both share |
| `PackageManifest.h/.cpp` | Reads `Package.json` |
| `ProjectPackages.h/.cpp` | Reads, changes and writes `Packages.json`. `enum class PackageSource { Engine, Folder, Git }` |
| `EnginePackages.h/.cpp` | Finds the engine's packages, their libraries and content; `LoadLibraries(names)` through `Core::SharedLibrary`, never unloaded |
| `PackageCheck.h/.cpp` | Checks a whole list: known names, needed packages present, same major version and at least the needed one, matching engine version, no name twice |

New files in `Editor/Source/Packages/`: `PackageInstaller.h/.cpp` (add, change, remove, download) and `GitPackages.h/.cpp` (runs `git` through `Core::Process`). Git packages are downloaded to `<Project>/Cache/Packages/<Name>`, which is already ignored by Git. `git` runs with `GIT_TERMINAL_PROMPT=0`, so it fails instead of waiting for a password, and addresses are passed after `--`. An address, revision or commit that starts with `-` is refused, wherever it comes from. Deleting or replacing a download never touches anything outside `Cache/Packages`: `GitPackages` checks that the resolved folder is directly inside it, and removes a link there without following it.

### Only what a project added is active

The editor always has all four libraries loaded, so it must act as if the others weren't there.

- New `Engine/Source/Reflection/ActiveModules.h/.cpp` holds the set of inactive module names; empty by default. `TypeRegistry::Find`, `GetAll`, `GetDerived` and the enum lookups skip inactive modules. New `TypeRegistry::FindInactive(name)` lets `LevelReader` name the package in its missing type warnings.
- `Level::CreateSubsystems` skips inactive ones, so no physics world is made.
- `AssetDatabase::RegisterImporter` takes the module name, and an importer of an inactive module counts as absent, so its assets are neither cooked nor shipped. `CookAll` already skips assets without an importer; it now logs one warning per missing package. The default text importers for Screen, Widget and StyleSheet are removed from `AssetDatabase`; the UI package registers its own.
- `ProjectService::OpenProject` sets the inactive modules before the asset database opens, and `CloseProject` clears them.
- The Create menu and the new asset menu leave out entries whose type or importer is inactive. The Tile Palette and the Sorting Layers settings show one line naming the package to add.

With this, a project behaves the same in the editor and in its game.

### How packages plug into the core

| Today | After |
|---|---|
| `Renderer` owns `SpriteCollector` and `SpritePass`, and `FrameContext` has `sprites` | New `Rendering/RenderFeature.h`: a class with `Collect(FrameContext&, const Level::Level*, const Math::Frustum&)` and `Draw(FrameContext&)`, and a registry of factories. Each `Renderer` makes its own. Features draw after `TransparentPass`. `Sprites::SpriteFeature` owns the collector, the pass and the items |
| `SpriteCollector` knows `Tilemap` | `Sprites::SpriteSource`, a registered interface that adds `SpriteItem`s. Tilemaps implements it and owns its chunk buffers. Sprites and tiles are still sorted together |
| `Camera` has `m_activeScreen`; `Framework/CameraScreen.*` draws it | A `UI::CameraScreen` component on the camera holds the screen. New `Framework/CameraOverlay.h`: an interface with `Draw(commands, camera, level, target, window)` and `OnLevelClosed()` (the player calls it between game tests), and a registry of factories. UI implements it with the code from `Framework/CameraScreen.cpp` |
| `RenderContext` starts and stops `UI::ScreenRenderer` | `RenderContext` creates the registered camera overlays after the renderer, destroys them before it, and has `DrawOverlays(...)` and `OnLevelClosed()`, which the player calls between game tests and `PlaySession` calls on Stop, before the played Level is destroyed |
| `ProjectProfile::Apply` sets the motion plane and the sorting layers | `ProjectProfile::OnApplied`, an event with the project kind and layers. Physics and Sprites subscribe when their library loads |
| `ShaderLibrary` reads one folder | `ShaderProgramInfo` names its package, and the library looks in that package's content folder. `ShaderCompiler` resolves an include next to the file first and then in the engine's shader folder |

`AssetType`, `GameCallback` and `ShaderProgram` stay closed lists in the core, and so do the contact callbacks on `EngineObject`. Framework then no longer depends on Physics or UI, nor Runtime on either.

### Building scripts

- `deimos_add_game_module` takes `PACKAGES` (engine libraries to link and include) and `SOURCES` (folders to compile). `GameCMakeLists.txt.in` gets both from `Packages.json`. Including a header of a package that wasn't added doesn't compile, because only added packages are on the include path.
- Folder and Git packages are compiled into the project's game module, so they hot reload with it.
- `deimos_generate_reflection` puts each source folder's generated files in its own subfolder, so two packages may have headers with the same name.
- `DeimosForgeSDK.cmake` gets the package libraries and include folders. The fingerprint covers the package headers.
- `GameSources::HasSources` and `IsModuleCurrent` (from `agent-loop.spec.md`) also look at package source folders and `Packages.json`, and the editor watches folder packages for changes.

### Shipping

`GameManifest` (`Game.json`) gets `packageLibraries`, the library names to load. `GameBuilder` copies only those libraries and the content folders of their packages, to `PackageContent/<Package>/`. The player loads them right after the manifest and before the asset database, because importers must be registered before any worker runs. In `--project` mode it uses `Packages.json`. The installed engine has the same layout, plus the package headers, which keep their path in the repository (`Packages/<Package>/Source/`).

### Upgrade to 0.3

The engine version becomes `0.3.0`, and `ProjectMigrations` gets two entries:

1. **AddEnginePackages** writes `Packages.json` with all four, and updates scripts for the 2D classes that moved: include lines (`Rendering/SpriteRenderer.h` → `Sprites/SpriteRenderer.h`), names written with their namespace (`Rendering::SpriteRenderer` → `Sprites::SpriteRenderer`), and after a `using namespace DeimosForge::Rendering;` the same line for `Sprites` or `Tilemaps` if the file uses a name from it (a namespace the file never includes would not compile). It uses a fixed table of the moved headers and public names and changes whole words only.
2. **MoveCameraScreens** goes through Level Collections, Variants and Templates. A `Camera` with `m_activeScreen` loses it and gets a `CameraScreen` component with one fixed id. An override of `m_activeScreen` becomes an override of `m_screen` on that id. A camera without a screen gets no component, unless the project overrides a camera's screen somewhere. A script that calls `GetActiveScreen` or `SetActiveScreen` gets a warning with file and line, because the right change depends on the script.

## 2.3 Decisions

1. **How fine are packages?** UI, Physics and Sprites, with Tilemaps as a feature, because a sprite game often has no tiles. Rejected: a package per module, which would make every project add a dozen.
2. **What is a feature?** A source folder that is compiled and shipped only when turned on. It works the same for engine and own packages and needs no `#if` in code.
3. **How are engine packages delivered?** As prebuilt shared libraries. Adding one takes seconds and no project has to compile Jolt. Rejected: compiling the engine per project.
4. **How are folder and Git packages delivered?** As source compiled into the game module. That gives them hot reload and debugging for free and avoids a binary per platform. Rejected: a library per package, which would need hot reload of many modules at once.
5. **Is the editor split too?** No. It links every package and hides the inactive ones. Loading editor parts on demand would be a plug-in system that nothing needs yet.
6. **Why filter types instead of unloading libraries?** Editor code refers to these classes directly, and a loaded library can't be unloaded safely.
7. **Do `AssetType`, `GameCallback` and `ShaderProgram` become open registries?** No. They are rows of names without package code, and folder and Git packages can't add asset types or shaders in this version. A closed `AssetType` also lets the editor still recognize a `.screen.xml` and say that UI is missing. Open them when a spec needs it.
8. **Do the contact callbacks leave `EngineObject`?** No. They are empty virtual functions that cost a game nothing, and moving them would break every script that uses them.
9. **How are versions chosen?** The project lists exact versions and a check says what doesn't fit. Rejected: version ranges with a resolver, which is a lot of machinery for a handful of packages.
10. **One file or a list plus a lock file?** One. Without ranges, the lock file would repeat the list.
11. **Why not in `Project.deimosproject`?** It is a reflected object, and reflection has no lists of structures.
12. **Why a commit and not a tag?** A tag can be moved; a commit can't.
13. **Do 2D classes get a new namespace?** Yes. A package whose code sits in another module's namespace would break the rule that namespace and module match. The upgrade rewrites scripts, and the backup protects them.
14. **Do upgraded projects get all packages or only those they use?** All. Scripts can use a package in ways a scan would miss, and removing one afterwards is one click.
15. **What does a new 3D project start with?** Nothing extra, since the point is to add only what is needed.
16. **Does the license file shrink with the packages?** No. One text with a few extra entries is harmless; a missing one is not.
17. **When is a change refused?** When it causes a problem the project didn't have before. A project with a broken package can still be repaired one package at a time. (2027-01-02)
18. **Why does every moved camera screen get the same component id?** A component id only has to be unique on its object. An override names the camera by an id that changes when assets are nested, so an id derived from the camera's could not be found from the override. (2027-01-02)

**Depends on:** `agent-loop.spec.md` (merged first) for `RunReport`, automated runs, `GameSources` and the game tests in the samples. Build this spec alone: it moves files that the later specs edit. `profiler.spec.md`, `core-gaps.spec.md` and `core-performance.spec.md` come after it.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done. After each block the engine builds, all tests pass and both samples run.

Baseline before starting: run `./build/bin/DeimosTests` and write the counts here (571 tests before `agent-loop`, 2 skipped). Also write down the size of a packaged empty project (13.2 MB on 2027-01-01).

Measured on 2027-01-02, on top of the unmerged `agent-loop` branch: 607 tests, 2 skipped (`ShaderDumpTests.DumpMetal` and one `FaultGuardTests` case that macOS cannot raise), 1 failing (`FrameworkTests.ObjectsSpawnedInEveryGameGetTheSameIds`, which `agent-loop` was still working on).

### A. Extension points, with everything still in one library
- [x] A1. Add `Rendering/RenderFeature.h/.cpp`. Move sprite collecting, drawing and `FrameContext::sprites` into `SpriteFeature`. `SpriteRenderingTests` and `TilemapTests` pass unchanged; add a test with a feature of its own that is collected and drawn once per view.
- [x] A2. Add `SpriteSource` and move the tilemap code of `SpriteCollector` behind it. The tests for sorting sprites against tiles still pass.
- [x] A3. Add `Framework/CameraOverlay.h/.cpp` and connect it to `RenderContext`, `PlayerApplication::RenderFrame` and `EditorPlaySession::RenderLevel`.
- [x] A4. Add `UI/CameraScreen.h/.cpp` and its overlay, remove `m_activeScreen` from `Camera` and delete `Framework/CameraScreen.*`. `EditorPlaySession` and the system tests use the component.
- [x] A5. Add `ProjectProfile::OnApplied` and use it for the motion plane and sorting layers. `Runtime` stores layers as its own small struct instead of `Rendering::SortingLayer`.
- [x] A6. Remove Physics and UI from the allowed includes of Framework and Runtime in `cmake/ModuleDependencies.cmake`. The build proves it.

### B. Move the code and split the libraries
- [x] B1. Move Physics and UI to `Packages/` with `git mv`. Move the 2D files and rename their namespaces. Update the editor, the tests and both samples. Remove the text importers from `AssetDatabase`.
- [x] B2. Add `cmake/DeimosPackages.cmake` and the four libraries. Extend `ModuleDependencies.cmake` and `CheckModuleDependencies.cmake`, with a check that a core module including a package header fails the build.
- [x] B3. Move `UI.hlsl`, `Sprite.hlsl` and the font. Add `package` to `ShaderProgramInfo`, package content lookup (`FileSystem::FindContentDirectory` covers both the source and the installed layout) and the second include folder in `ShaderCompiler`. Update `ShaderProgramTests` and `UITests`.
- [x] B4. Extend the SDK file, the fingerprint and the install rules. `EngineFingerprintTests` covers a changed package header. `EngineClassesView` and `ComponentInspector` recognize package classes as engine classes and find their headers.
- [x] B5. Check that no class has static data that is read from another library without a function, which Windows would not link.

### C. Package files and active modules
- [x] C1. Add `PackageSchema`, `PackageManifest`, `ProjectPackages`, `EnginePackages` and `PackageCheck`, and the four `Package.json` files. Tests in `Tests/Runtime/PackageTests.cpp`: both files are read and written without loss; each rule of `PackageCheck` has a failing case that names the packages; a damaged file is an error, not a crash; a name with `../` is refused in `Package.json` and in `Packages.json`, for a package, a feature and a dependency.
- [x] C2. Add `ActiveModules` and use it in `TypeRegistry`, `Level::CreateSubsystems` and `AssetDatabase`. Tests: an inactive module's types can't be found or listed; no physics world is made; its assets aren't cooked and a build with such an asset succeeds with a warning; a Level with a collider loads, saves and loads again with the collider's values kept, and works once Physics is active.
- [x] C3. Set the active modules in `ProjectService`. Hide or explain the editor parts listed in 2.2. Check with screenshots of a project without packages.
- [x] C4. `Project::Create` writes `Packages.json`: empty for 3D, Sprites for 2D. Update `Project2DTests` and `ProjectTemplateTests`. Give `SampleDescription` a list of packages.

### D. Scripts and shipped games
- [x] D1. Extend `deimos_add_game_module`, `deimos_generate_reflection` and `GameCMakeLists.txt.in` as in 2.2, and generate the values in `ProjectTemplates::GameCMakeLists`.
- [x] D2. Extend `GameSources` and the editor's file watching to package folders.
- [x] D3. Add `packageLibraries` to `GameManifest`. Copy only the added packages in `GameBuilder`. Load them in the player, in both modes.
- [x] D4. Tests in `Tests/System/PackageBuildTests.cpp`: a project without packages builds and runs, and its folder has none of the four libraries and no `PackageContent`; a script that includes `Physics/Rigidbody.h` fails to compile without Physics and compiles with it; a game with only Sprites has just that library; a folder package with one component and one feature compiles into the game, with the feature's class present only when it is on.
- [x] D5. Extend `PortableEngineTests` so the installed engine builds a game with Physics.

### E. Adding and removing
- [x] E1. Add `PackageInstaller`: add, change and remove for engine and folder packages, with the packages they need. Nothing is written when the check fails.
- [x] E2. Add `GitPackages`: turn a revision into a commit, download, and use the recorded commit when a project opens. Tests use a local repository made by the test: a tag is recorded as its commit; moving the tag changes nothing until the package is added again; deleting the cache and opening the project downloads the same commit; an unknown address or revision, and one that starts with `-`, gives an error and leaves `Packages.json` as it was; replacing a download that is a link to a folder elsewhere leaves that folder untouched.
- [x] E3. Add `--list-packages`, `--add-package`, `--remove-package` and `--upgrade` as automated runs, and the `packages` list in `RunReport`. Test each with exit code and JSON, including removing a package another one needs.
- [x] E4. Add `Panels/ProjectSettings/PackagesSection.h/.cpp` and draw it in `ProjectSettingsPanel`. A change goes through `ProjectSession`, so unsaved changes are asked about. Check with a screenshot.

### F. Existing projects
- [x] F1. Set the engine version to `0.3.0` and add the two migrations in new files `Runtime/PackageMigration.*` and `Runtime/CameraScreenMigration.*`. Tests in `ProjectUpgradeTests`: a 0.2 project gets all packages; its 2D scripts compile after the upgrade, in each of the three ways of naming a class; a camera's screen and an override of it arrive on the component; names that only contain a moved name are left alone.
- [x] F2. Update the samples: ArenaDemo gets Physics and UI, PlatformerDemo gets Physics and Sprites with Tilemaps. Edit the authored assets by hand, because `DEIMOS_EXPORT_SAMPLE=1` gives every object a new id. Their system and game tests pass.

### G. Documentation
- [x] G1. Update `CLAUDE.md`: repository layout, package and extension point rules, module boundaries, the names that moved, and how to add an engine package.
- [x] G2. Update `README.md`: repository contents, and a Packages section with the commands and the two files.

### Z. Wrap-up
- [x] Z1. Full build and `./build/bin/DeimosTests`.
- [x] Z2. Manual check: upgrade a copy of each 0.2 sample and play it; make an empty project, add Physics in the editor, drop a cube on a plane, remove Physics, save, add it again and see the cube still fall; package it both ways.
- [x] Z3. Write the sizes of a packaged empty project, and of one with each package, in this spec and the pull request.
- [x] Z4. Say in the pull request that Windows was not built. List what to check there first: exported symbols of the four libraries, loading them from the game's folder, and the linker files in the SDK.

Results on 2027-01-02, macOS, with `main` merged: 645 tests, 0 failed, the same 2 skipped.

Size of a packaged empty 3D project (RelWithDebInfo):

| Packages | Bytes |
|---|---|
| Before this spec | 13,596,564 |
| None | 9,669,451 |
| Physics | 11,780,745 |
| UI | 11,892,531 |
| Sprites | 9,971,403 |
| Sprites with Tilemaps | 10,216,029 |

Checked by hand: both 0.2 samples upgraded, compiled and played. A cube fell onto a plane with Physics, stayed in the air without it, and fell again once it was added back. That game was packaged from the repository and from the portable engine. Saving a level while its package is missing was checked by `ActiveModuleTests` and not by hand, because automated runs don't save.
