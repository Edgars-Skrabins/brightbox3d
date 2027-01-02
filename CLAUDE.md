# DeimosForge

C++20 3D and 2D game engine: an Unreal-style gameplay framework, a Unity-style editor, and C++ hot reload. Feature specs live in `specs/shared/`; `specs/personal/` is gitignored. The README only describes the engine, its tech stack and how to build and launch it; it never mentions other engines.

## Repository layout

| Path | Contents |
|---|---|
| `Engine/Source/<Module>` | Engine shared library `libDeimosForge`. Modules: `Core`, `Math`, `Platform`, `RHI` (Metal + DX11), `Reflection`, `Serialization`, `Assets`, `Geometry`, `Level`, `Rendering`, `Framework`, `Runtime`. Each module is its own CMake object library |
| `Packages/<Package>` | Engine packages `Physics` (Jolt), `UI` and `Sprites` (with the feature `Tilemaps`): `Package.json`, `Source/<Module>`, `Content/` and `Features/<Feature>/Source/<Module>`. Each module is its own shared library (`DeimosPhysics`, `DeimosUI`, `DeimosSprites`, `DeimosTilemaps`) |
| `Engine/Content` | Runtime content shipped with every game: HLSL shaders. `Shaders/ShaderBindings.h` holds every shader slot number for both HLSL and C++. `Shaders/ThirdParty` is fetched at configure time and gitignored |
| `Editor/Source` | Editor. Built as the static lib `DeimosEditorCore` plus the `DeimosEditor` exe. `Panels/` holds dockable windows, `Services/` the editor services owned by `EditorContext`, `Commands/` the command system, `ImGui/` the backends |
| `Editor/Content` | Editor-only content: `AssetTemplates/` and `ScriptTemplates/` (starter files), and `Fonts/ThirdParty/Lucide` (icon font, fetched at configure time and gitignored) |
| `Player/Source` | `DeimosPlayer`, the standalone runtime used by packaged games. `GameTestRunner` runs a project's game tests |
| `Tools/DeimosHeaderTool` | Reflection code generator. It writes a `.gen.cpp` per reflected header |
| `Tests/<Area>` | GoogleTest suite `DeimosTests`. `System/` builds and runs a full packaged game |
| `Samples/ArenaDemo`, `Samples/PlatformerDemo` | Sample 3D and 2D game projects, used by the system tests |
| `Samples/Benchmarks` | Project with one Level per benchmark, filled by its `BenchmarkSpawner`, and `Budgets.json` with the limits for time, memory and package sizes |
| `cmake/` | `Dependencies.cmake` (FetchContent), `DeimosReflection.cmake`, `DeimosModule.cmake` (compile options shared by core and package modules), `DeimosPackages.cmake` (`deimos_add_engine_package`), `DeimosGame.cmake` (game module builds), `EnginePackage.cmake` (the SDK file and the portable engine folder), `EngineFingerprint.cmake` (the hash of everything scripts compile against, used by the engine build and before every script compile), `ThirdPartyLicenses.cmake` (the license list shipped with the engine and with games), `ModuleDependencies.cmake` (allowed module includes) and `CheckModuleDependencies.cmake` (the build-time check) |
| `specs/` | `shared/`: feature and bug fix specs, committed. `personal/`: private notes and reference images, gitignored |

## Tech stack

- **Build:** CMake 3.24+, FetchContent only, nothing vendored by hand. Outputs go to `build/bin`.
- **Libraries:** GLFW 3.4, RapidJSON, stb, ufbx, Dear ImGui (docking) + ImGuizmo, pugixml, Yoga, FreeType + msdf-atlas-gen, Jolt Physics, SMAA, Lucide icons, glslang + SPIRV-Cross (macOS only), Ninja (builds game modules), GoogleTest.
- **Rendering:**
  - Shaders are written once in HLSL. FXC compiles them on Windows; glslang → SPIRV-Cross translates them to Metal on macOS.
  - Math is row-vector with row-major matrices, left-handed, Y up.
- **Platforms:** macOS/Metal and Windows/DX11 are both built and tested.

## Build, run, test

```bash
cmake -S . -B build
cmake --build build -j
./build/bin/DeimosTests
./build/bin/DeimosEditor Samples/ArenaDemo
```

To regenerate the sample's authored assets (Level, Player Variant) after changing the system test: `DEIMOS_EXPORT_SAMPLE=1 ./build/bin/DeimosTests --gtest_filter='*SystemTests.*'`.

Editor automation flags, useful for visual checks: `--select <name>`, `--play`, `--build`, `--frames N`, `--screenshot <png>`, `--play-screenshot <png>`, `--create-project` (add `--2d` for a 2D project), `--add-panel <EditorWindow id>` (for example `--add-panel Terminal`), `--compile`, `--upgrade`, `--list-packages`, `--add-package <address>`, `--remove-package <name>`, `--input <json>` (scripted input for the played game), `--results <json>`. The player takes `--project`, `--frames`, `--screenshot`, `--input`, `--results`, `--profile <json>`, `--level <path>`, `--test` and `--test-name <class>`. To check UI work, take a screenshot and look at it:

```bash
./build/bin/DeimosEditor Samples/ArenaDemo --select Crate --frames 60 --screenshot /tmp/shot.png
```

To find out what is slow, profile the player and read the JSON. `scopes` and `gpuPasses` are sorted by time:

```bash
./build/bin/DeimosPlayer --project Samples/ArenaDemo --frames 600 --profile /tmp/profile.json
```

The benchmarks run only when asked for, and only give right numbers on a quiet machine:

```bash
DEIMOS_RUN_BENCHMARKS=1 ./build/bin/DeimosTests --gtest_filter='BenchmarkTests.*'
```

To check gameplay, compile the project, then run its game tests and read the JSON:

```bash
./build/bin/DeimosEditor Samples/ArenaDemo --compile --results /tmp/compile.json
./build/bin/DeimosPlayer --project Samples/ArenaDemo --test --results /tmp/tests.json
```

## Architecture

- **Object model:** `Reflection::EngineObject` is the root of every reflected class and declares the lifecycle callbacks once. `Level::LevelObject` lives in the world and owns `Level::LevelObjectComponent`s. `Framework::PlayableLevelObject` is possessed by a `Framework::PlayerController`. `GameModeBase`, `GameStateBase`, `PlayerController`, `Level::LevelBehavior` and level subsystems are Level-owned EngineObjects, not world objects.
- **Packages:** a project lists its packages in `Packages.json` (`Runtime::ProjectPackages`); a package describes itself in `Package.json` (`Runtime::PackageManifest`).
  - Engine packages are prebuilt libraries. Packages from a folder or Git are source compiled into the game module; Git downloads go to `Cache/Packages/`.
  - `Runtime::PackageCheck` says what doesn't fit together. Change a project's packages only through `Editor::PackageInstaller`.
  - The editor and `DeimosTests` link every engine package. `DeimosPlayer` links only `libDeimosForge` and loads the packages of its game, so engine core and player code never include a package.
  - `Reflection::ActiveModules` hides the types of packages a project hasn't added from `TypeRegistry::Find` and every list; `TypeRegistry::FindInactive` finds them for messages. Editor UI that needs a missing package draws a `PackageHint`.
  - The core reaches packages through `Rendering::RenderFeature`, `Framework::CameraOverlay`, `AssetDatabase::RegisterImporter` and `Level::LevelSubsystemRegistry`. The `Sprites` package has `Sprites::SpriteSource` for its own feature.
  - **New engine package:** add `Packages/<Name>/Package.json` and its source, list the module, its source folder and its allowed includes in `cmake/ModuleDependencies.cmake`, and call `deimos_add_engine_package` in `Packages/CMakeLists.txt`.
- **Camera screens:** a `UI::CameraScreen` component on a `Camera` holds the screen drawn over its view.
- **Gameplay settings** live per Level (`gameMode` and `levelBehavior` in the Level's settings), read through `Framework::LevelGameplaySettings`.
- **Assets:** `LevelObjectTemplate` (`.template`) can't be placed; `LevelObjectVariant` (`.variant`) is placed or spawned (`Level::Spawn`) and may be based on a Template.
- **AssetDatabase threading:** worker threads may only call `LoadAsset` / `Load<T>`, `FindLoaded` and `GetImporter`. Everything else (`Refresh`, file operations, `Open`/`Close`, and the `AssetRecord` pointers `FindRecord` returns) is main-thread only. Importers are registered at startup, before any worker runs. The database uses a plain mutex: public members lock, private helpers never do, so a locked member must call the private helper (`FindRecordUnlocked`, `ImporterFor`), never another public member.
- **Duplicating assets:** use `Level::LevelSerializer::DuplicateAsset`; `AssetDatabase::DuplicateAsset` leaves a copied Level sharing its collections with the original.
- **Level files on disk:** `Level::LevelFileStamps` remembers which version of each file a Level was read from. `LevelSerializer` refuses to save over a file that changed since; `LevelConflictDialog` reloads the Level or asks.
- **Cooked files:** read lists with `BinaryReader::ReadList`, which never trusts a stored count.
- **Scripts:** game code lives in `<Project>/Scripts/` (`ProjectLayout::ScriptsFolder`), separate from `Assets/`, and is compiled by `HotReload`. The editor's `ScriptLibrary` (on `EditorContext`) pairs `Name.h`/`Name.cpp` into one script; `Scripts/ScriptFiles` does create, rename (updates every script that uses the class and adds a `TypeRedirectRegistration`), move and delete (to the Trash). New scripts come from `ScriptTemplate` entries, each with `.h.in`/`.cpp.in` files in `Editor/Content/ScriptTemplates/` using the `@CLASS@` placeholder.
- **Game errors:** every call into game code goes through `Reflection::GameCall`, which names the object and the `GameCallback`. An exception disables that object or component and pauses PlayMode; a memory fault, caught by `Core::FaultGuard`, abandons the played level and stops PlayMode. Never call a lifecycle callback directly, and never call game code while holding a lock.
- **Automated runs** (`--frames`, `--compile`, `--build`, `--test`): any logged error makes the exit code 1, and a crash of the player makes it 3. Log an error only when something failed, and never end a run on a failure that isn't logged. Frames are a fixed 1/60 s (`FrameTiming::Fixed`), objects spawned in the game get numbered ids (`Level::NumberNewObjects`) so runs repeat exactly, and no window is ever shown (`Window::KeepInBackground`, also used by `DeimosTests`).
- **Game tests:** classes derived from `Framework::GameTest` in a project's `Scripts/`. Each runs in a freshly loaded Level, uses `Press` / `Release` for input, `Expect` for checks and `Finish` to end.
- **Destroying objects:** no game code may run while destroyed objects are taken out of the hierarchy (`Level::FinalizeDestroy`). Callbacks and subsystem hooks run before that, destructors after.
- **Running games:** only `Framework::GameHost` owns a running Level. The player, `GameTestRunner` and the editor's `PlaySession` each start the game through one and never keep a pointer to its Level across `Update`, because `Game::OpenLevel` replaces it there.
  - Whatever points into a Level is released in `GameHost::OnLevelClosing`, which comes before every switch and stop.
  - Scripts use the static `Framework::Game` (Levels, quit, game data, saves, window). `GameData` and the running `GameTest` are the only objects that move to the next Level.
  - `Runtime::SaveDirectory` decides where saves are, `Runtime::WindowSetup` applies `WindowSettings` to a window and its swapchain.
- **Timers:** `Level::LevelTimers` (`Level::GetTimers()`) drops every timer when a game module unloads, because callbacks are code of that module.
- **Gamepads:** a new button or axis goes into `GamepadButton` / `GamepadAxis` (`Platform/Key.h`), its name into `KeyNames`, and its GLFW source into `GamepadDevices`. Only a focused window reads devices, so tests and automated runs never do.
- **Main loops:** every iteration of the editor and player loops opens a `Platform::AutoreleasePool`.
- **Profiling:** a new system or render pass measures its work with a `Core::ProfileScope`. Its `Core::ProfileMarker` goes in the module's `ProfileMarkers.h`; a `RenderPass`, `RenderFeature` or `CameraOverlay` returns it from `GetMarker()`. Updates of objects and components are measured by type already. Measure a group of calls, never each of thousands of cheap ones.
- **Budgets:** change `Samples/Benchmarks/Budgets.json` only on purpose, with the reason in the commit message.
- **Pipelines:** `PipelineKey` decides which pipelines are shared. New state in `RHI::PipelineDesc` must also be added to `PipelineKey` and `PipelineKeyHash`.
- **2D games:** `Runtime::ProjectKind` is stored in the project and applied by `ProjectProfile::Apply` (texture import defaults, `MotionPlane`, sorting layers). 2D uses the X/Y plane with the camera looking along +Z. In the `Sprites` package, `SpriteCollector` sorts the sprites together with what each `SpriteSource` adds (tilemap chunks), and `SpritePass` draws them. Code that reads the projection must handle `RenderView::IsOrthographic()`.
- **Hot reload:** engine-owned state lives in `EngineObjectState`, `LevelObjectState` and `ComponentState`, moved whole by `ObjectReplacer`. Raw pointers between objects survive a reload only through `CarryReferences`.
- **Members after a reload:** a member that is neither reflected nor carried by `CarryReferences` is reset to its default.
- **Engine changes:** after engine headers change, rebuild the engine and restart the editor; until then scripts don't compile and games don't build.
- **Engine versions:** a project opens only in an engine with the same major and minor version; an older project is upgraded first. When project data is renamed or moved, add a migration to `ProjectMigrations`. When a class that scripts use moves, `PackageMigration` shows how to update them.
- **Module boundaries:** `cmake/ModuleDependencies.cmake` is the single source of truth; the build fails on a forbidden `#include`. Add a module there before using it. Core modules never include a package.
- **New libraries:** add the license of every new library to `cmake/ThirdPartyLicenses.cmake`.
- **Renamed classes:** add a `Reflection::TypeRedirectRegistration<NewType> s_redirect("OldName");` so saved files with the old name still load.
- **Level subsystems** register by type: `Level::LevelSubsystemRegistry::Register<MySubsystem>()`.

## Code conventions

- **No comments in code**, anywhere.
- **Naming:**
  - PascalCase for types, functions, enum values and constants.
  - camelCase for locals and parameters.
  - `m_` prefix for members.
  - Allman braces, 4-space indent.
- **Namespaces:** `DeimosForge::<Module>` (for example `DeimosForge::Rendering`); editor code goes in `DeimosForge::Editor`.
- **Includes:**
  - In a `.cpp`, the file's own header comes first.
  - Then project headers, alphabetical, as `"Module/File.h"`.
  - Then third-party headers (`<imgui.h>`), then std headers.
- **Singletons** use `static T& Get()`, backed by `static T* x = new T();`.
- **Reflection:**
  - Typed designated initializers, fields in declaration order: `DeimosClass(.category = Categories::Gameplay, .icon = Icon::Flag, .abstract = true)`, `DeimosProperty(.edit = Edit::Anywhere, .category = Categories::Physics)`, `DeimosUIProperty(.access = UIAccess::Read)`, `DeimosEnum()`, plus `DeimosBody()` in the class.
  - Never pass strings as metadata. Categories are `constexpr Reflection::Category` values and display names are `constexpr Reflection::DisplayName` values (`.displayName = DisplayNames::Position`), both in each module's `Categories.h`. Without a display name, the member name is prettified.
  - CMake generates `.gen.cpp` files; never edit them.
- **No strings in typed APIs:** use enums and types so the IDE lists what's possible.
- **No flag parameters:** a `bool` option is an enum (`TransformSpace`, `SelectionMode`, `FieldAccess`, ...). A position that may mean "append" is `std::optional<size_t>`; indices are `size_t`.
- **Errors:**
  - A function that can fail returns `Core::Result<T>` (`Core/Result.h`): a value or a typed `Core::Error` (`Core/Error.h`, an `EngineText` id plus its arguments). Editor code returns `Core::Result<T, EditorError>` (`EditorText` ids). Never use `std::string& error` out-parameters.
  - A function never logs its own failure. The caller decides, logging `GetError().GetText()` once or wrapping it as an argument of its own error.
  - Asset loads report with `Assets::ReportLoadFailure`, which stays silent when the asset is unset or missing (`Assets::IsAbsentAsset`).
- **Editor text:** no user-visible string literal in editor code. Add an entry to `Editor/Source/EditorText.h/.cpp` and use `Text(EditorText::X)` or `Text(EditorText::X, args...)` (`std::format` placeholders). ImGui `##` IDs and persistence keys are the only other strings. Window titles come from `EditorWindow` (`WindowTitle`).
- **Commands:** every toolbar button, menu item and shortcut is a command. Add a `CommandId`, register it in `Editor/Source/EditorCommands.cpp`, and draw it with `CommandButton`, `CommandMenuItem` or `DrawToolbar`. Panels dispatch their own scope with `CommandRegistry::Get().DispatchShortcuts(scope)`.
- **Editor colors:** never hard-code a color. Add an entry to `EditorColor` / `ColorInfos` in `Editor/Source/EditorPreferences.*` and read it with `EditorColorVec4` / `EditorColorU32`. Theme-wide ImGui colors are derived in `Editor/Source/Theme.cpp`.
- **Icons:** use `Icon::` (every Lucide icon is generated into `Core/Icon.h`) and draw it with `IconGlyph(Icon::X)` or `IconLabel`. Icon-only buttons use `IconButton(Icon::X, EditorText::Tooltip)`, or `CommandButton(id, 0, CommandButtonStyle::IconOnly)` for commands, so the glyph is centered. Classes declare theirs with `DeimosClass(.icon = ...)`.
- **Selection highlight:** wrap list and tree panels in `PushSelectionColors()` / `PopSelectionColors()`.
- **Window ids:** window titles end in a fixed `###Id` from `EditorWindow`, and the first instance of a panel uses it without a suffix. Never change an id, or saved layouts are lost.
- **Asset file names:** a file named after an object gets its path from `AssetDatabase::MakeUniquePath(folder, name, type)`, which makes the name valid and unique.
- **Inspector hooks:** an object hides properties that don't apply by overriding `EngineObject::IsPropertyVisible` (compare `property.GetValuePointer(this)` with the member, no names). `OnPropertyEdited(property)` runs only for user edits in the Inspector, before `OnPropertiesChanged`; loads and undo call only `OnPropertiesChanged`.
- **Panels:** dockable panels derive from `EditorPanel` (`Editor/Source/Panels/EditorPanel.h`) and open their window with `BeginWindow()`. Any panel can exist more than once, so per-instance state lives in the panel, never in a service. Look panels up through `EditorApplication` (`GetActiveLevelView()`, `GetAssets()`, ...), which returns `nullptr` when none is open. They are owned by `PanelHost`. Panels save their own state with `SaveState` / `LoadState` into `EditorPanels.json`.
- **Logging:** engine and editor code log through `Core::Log` (tagged `LogSource::Engine`). Game code logs through `DeimosForge::Debug::Log` / `LogWarning` / `LogError` (`Core/Debug.h`, tagged `LogSource::Game` with the caller's file and line).

## Code quality

- **One responsibility per file.**
  - Split a class that does several jobs.
  - Stateful pieces become classes owned by their parent. Stateless helpers become namespaces of free functions.
  - A large class may spread its member definitions over files named by responsibility (`Level.cpp`, `LevelObjects.cpp`, `LevelPlay.cpp`).
  - A long function is broken into named steps.
- **No duplication.** Before writing a helper, check the shared utilities below.
- **No hard-coded strings.**
  - User-visible engine text (logs, errors, default names) goes in `Engine/Source/Core/EngineText.h/.cpp` and is read with `Core::Text(Core::EngineText::X, args...)`.
  - Editor UI text goes in `EditorText`.
  - Text that names an engine type uses a `{}` placeholder filled with the type's name: `TypeName<T>()` / `AssetTypeLabel<Type>()` (`Editor/Source/Labels.h`) or `Assets::AssetTypeName(type)`.
  - Paths and file names live in layouts: `Core::EngineLayout` (engine content), `Editor::EditorLayout` (editor content, user settings files, build tools), `Runtime::ProjectLayout` and `Runtime::BuildLayout`.
  - Per-asset-type data lives in the `AssetType` table (`AssetTypeName`, extensions, `NewAssetName`, `IsCreatableAssetType`, `MatchedExtension`); editor-only per-type data in `AssetTypeStyle`.
  - Starter content for new assets lives in `Editor/Content/AssetTemplates/`.
  - Identifiers used in more than one place are one named constant (popup IDs) or an enum (`Core::LogCategory`, `RHI::VertexSemantic`).
  - File format keys live in each module's schema header (`LevelFileSchema`, `AssetFileSchema`).
  - Fixed sets of options are enums, never strings.
- **No magic numbers.** Name constants. Editor sizes are `EditorMetric` entries in `Editor/Source/Theme.h`, read with `ScaledMetric(EditorMetric::X)`.
- **Shared utilities:**

| Utility | Where | Use for |
|---|---|---|
| `Core::StringUtils` | `Engine/Source/Core/StringUtils.h` | Split, trim, case, prefix and suffix checks, `PrettifyName`, `Widen` (Windows) |
| `ColorSpace` | `Engine/Source/Math/ColorSpace.h` | sRGB to linear conversions |
| `MipGenerator` | `Engine/Source/Rendering/MipGenerator.h` | Box-filter mip chains for 8-bit and float pixels |
| `AssetDatabase::IsIgnoredPath`, `ResolveReference` | `Engine/Source/Assets/AssetDatabase.h` | Which files are assets, and resolving asset references |
| Reflected import settings | `TextureImportSettings`, `ModelImportSettings` | Importer options, drawn by the Inspector like any object |
| `JoltConversions`, `MetalConversions`, `DX11Conversions` | `Packages/Physics/Source/Physics/`, `Engine/Source/RHI/Metal/`, `Engine/Source/RHI/DX11/` | Engine types to backend types |
| `DragDrop` | `Editor/Source/DragDrop.h` | Typed drag and drop payloads (`DragDropPayload`) |
| `InlineRename` | `Editor/Source/Widgets/InlineRename.h` | Rename in place in lists and trees |
| `CreateMenuRegistry` | `Editor/Source/CreateMenuRegistry.h` | Create menu entries. Built-ins go in `EditorCreateMenu.cpp`; reflected classes appear automatically |
| `ValueDrawers` | `Editor/Source/ValueDrawers.h` | Drawing one property value per `PropertyKind` |
| `AssetTypeStyle` | `Editor/Source/Panels/Assets/AssetTypeStyle.h` | Icon and color per `Assets::AssetType`, and the icon-plus-name row label |
| `AssetActions` | `Editor/Source/Panels/Assets/AssetActions.h` | Asset operations shared by the Assets layouts and commands (open, rename, move by drop, copy path) |
| `IconButton`, `DrawCenteredIcon` | `Editor/Source/Theme.h` | Square icon buttons and centered glyphs at any size |
| `ScriptLibrary`, `ScriptFiles` | `Editor/Source/Services/ScriptLibrary.h`, `Editor/Source/Scripts/ScriptFiles.h` | Finding scripts in `Scripts/`, and script and script-folder file operations |
| `Platform::Shell::MoveToTrash` | `Engine/Source/Platform/Shell.h` | Deleting files recoverably |
| `TypeInfo::GetHeaderPath`, `FileSystem::EngineSourceDirectory` | `Engine/Source/Reflection/TypeInfo.h`, `Engine/Source/Core/FileSystem.h` | Locating a reflected class's header |
| `ReflectedAssetImporter`, `ReflectedAssetInspector` | `Engine/Source/Rendering/ReflectedAssetImporter.h`, `Editor/Source/Panels/Inspector/ReflectedAssetInspector.h` | Importing and editing assets that are one reflected object (materials, sprite sheets, animations, tile sets) |
| `SpriteSheetView`, `TileBrush`, `ObjectBounds` | `Editor/Source/Widgets/SpriteSheetView.h`, `Editor/Source/TileBrush.h`, `Editor/Source/ObjectBounds.h` | Drawing a sheet's frames, tile lines, rectangles and fills, and the bounds of any object |
| `RunReport` | `Engine/Source/Runtime/RunReport.h` | The results and exit code of an automated run |
| `ProfileReport` | `Engine/Source/Runtime/ProfileReport.h` | The JSON of a profiled run |
| `InputScript` | `Engine/Source/Runtime/InputScript.h` | Scripted input by frame, read from JSON |
| `GameSources` | `Engine/Source/Runtime/GameSources.h` | Whether a project has scripts, and whether its compiled module is newer than them |
| `GameTest` | `Engine/Source/Framework/GameTest.h` | Base class of a project's gameplay tests |
| `ButtonAction`, `AxisAction` | `Engine/Source/Framework/InputAction.h` | Input with keyboard, mouse and gamepad bindings, read through `PlayerController` |
| `SampleProjectTests` | `Tests/System/SampleProjectTests.h` | Authoring, building and running a sample project with one or more Levels end to end |
| `InspectorEdit` | `Editor/Source/Panels/Inspector/InspectorEdit.h` | Turning a drag or typed value in the Inspector into one undo step |
| `CollectionEditService` | `Editor/Source/Services/CollectionEditService.h` | Creating, adding, renaming and removing Level Collections with undo |
| `TestUtilities` | `Tests/Common/TestUtilities.h` | `MakeTempDirectory` (deleted when the test ends), `TestOutputPath` (reads `DEIMOS_TEST_OUTPUT`), `CleanEnvironment` (starts programs without the user's settings), `CreateTestRenderContext`, `Succeeded(result)` (asserts a `Core::Result` and prints its error) |

## Workflow rules

- Run `DeimosTests` before presenting work. After a gameplay change in a sample, run its game tests with `--test`. For editor UI changes, also check a screenshot.
