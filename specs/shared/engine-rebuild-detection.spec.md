# Engine rebuild detection — Spec

**Type:** bug fix
**Status:** done
**Last updated:** 2027-01-01

# Part 1 — Business logic and usage

Game scripts are compiled against the engine's headers. If a header changes, the compiled game code no longer fits the engine, even when the engine version stays the same.

**What goes wrong.** The engine only compares versions. `EngineStamp` writes `Core::EngineVersion` into the project's `Binaries/` folder and accepts any game code with the same version. After an engine header change and a rebuild at the same version, old game code is still loaded, played and shipped.

**How to reproduce** (confirmed on macOS at bbc4cbb, with a throwaway clone):

1. Build the engine. Run `BrightEditor Samples/ArenaDemo --build`, then `BrightPlayer --project Samples/ArenaDemo --frames 30`. The player exits with 0.
2. In `Engine/Source/Framework/PlayableLevelObject.h`, add `float m_eyeHeights[64] = {};` before `m_controller`, and a new virtual function before `OnPossessed`. Keep the version and rebuild the engine.
3. Run the same player command. It loads the old module and crashes: `ArenaGameMode::GameMode setup failed: invalid memory access at address 0x800000038`, exit code 3.

Three related problems come from the same cause:

- **Editor startup.** The editor loads the old module first and only then recompiles it in the background.
- **Edited headers.** If headers are edited but the engine is not rebuilt, the editor compiles the scripts against the edited headers, marks the result as current and ships it with the old engine. Confirmed: no error is shown.
- **Missed recompiles.** Ninja compares file dates. A changed header with an old date is missed (`ninja: no work to do`). Installing a portable engine keeps the headers' original dates, so this can happen when one is reinstalled over itself.

**What should happen instead.** The engine has a fingerprint computed from everything scripts compile against. Game code compiled with another fingerprint is outdated, whatever the version says.

- **Users:** people who change the engine's source, and people who replace a portable engine with another build of the same version.
- **Usage:**
  - *Opening a project after an engine header change:* the old game code is not loaded. The Terminal says it was compiled with another build of the engine, the toolbar shows "Game code needs compiling", and the editor compiles it in the background as it does after a version change. Until that finishes, the level has no game classes. If the scripts no longer compile, no game code is loaded until they are fixed.
  - *Running the player on a project with outdated game code:* it stops with an error that says to open the project in the editor.
  - *Building the game with outdated game code:* the build stops and says to compile first.
  - *Compiling when the engine on disk is not the one the editor is running* (rebuilt while the editor is open, or headers edited and not built yet): the compile is refused. The Terminal says to rebuild the engine if its source was edited, and then to restart the editor. The toolbar shows "Engine changed". Game code that is already loaded stays loaded. As with any failed compile, PlayMode stops.
  - *Building the game in that situation:* the build stops with the same explanation.
  - *Undoing the header edit:* the next compile works again, without a restart.
- **Rules:**
  - Changes only in engine `.cpp` or `.mm` files do not make game code outdated.
  - A version change still makes game code outdated.
  - The same engine content gives the same fingerprint in any folder, so a portable engine and the source build it was installed from accept each other's game code.
  - After a fingerprint change, every script is compiled again once. This repeats until a compile succeeds.
  - Projects from before this fix have no fingerprint, so their game code is compiled again once.
  - Packaged games do no check. They contain their own matching engine.
- **Out of scope:**
  - Blocking Play while game code is outdated. The level plays without its scripts, as it does today after a version change.
  - Engine source copied into a project (`0011-engine-source-in-project.md`), which is separate work.
  - Detecting a different compiler or changed engine compiler flags, other than the build type.
  - Compiling scripts with a portable engine whose folder has square brackets in its path. The CMake shipped with it does not pass the C++20 flag there, with or without this fix.
  - Watching engine headers continuously. They are checked when a compile starts.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies. The fingerprint uses CMake's `file(SHA256)` and `string(SHA256)`. CMake is already needed to compile scripts and is shipped with the portable engine. Hashing all 258 current headers took about 20 ms.

## 2.2 Structure

### Fingerprint script (new: `cmake/EngineFingerprint.cmake`)

One script computes the fingerprint everywhere, so there is only one algorithm. It runs with `cmake -P` and takes `-DBRIGHT_SDK=<path to BrightBox3DSDK.cmake>`, which it includes to find its inputs:

| Input | Found through | Name used in the hash |
|---|---|---|
| Engine headers, `*.h` recursively | `${BRIGHT_ENGINE_SOURCE_DIR}/Engine/Source` | `Engine/<relative path>` |
| Generated headers, `*.h` recursively | `${BRIGHT_ENGINE_GENERATED_INCLUDE}` | `Generated/<relative path>` |
| RapidJSON headers, `*.h` recursively | `${BRIGHT_RAPIDJSON_INCLUDE}` | `RapidJson/<relative path>` |
| `BrightGame.cmake`, `BrightReflection.cmake` | `${BRIGHT_ENGINE_SOURCE_DIR}/cmake` | `cmake/<file name>` |
| Build type | `${BRIGHT_ENGINE_BUILD_TYPE}` | `BuildType` |

Headers are searched for in the folders above, unless the SDK file sets `BRIGHT_ENGINE_HEADER_LIST`. Then exactly the headers in that list are hashed, and a missing one counts as a change. Only the portable engine's SDK file sets it. Files left behind by an earlier installation, or added by the operating system, are therefore ignored there, and brackets in its path cannot break the search.

The fingerprint is the SHA-256 of the sorted list of names and content hashes. Absolute paths and file dates never go into it. The version is covered because `Core/EngineInfo.h` is an engine header.

The script has two modes:

- **Write:** with `-DOUTPUT_SOURCE=<.cpp>`, `-DOUTPUT_TEXT=<.txt>` and `-DOUTPUT_HEADERS=<.txt>`, it writes the C++ source that defines the fingerprint, a text file with only the fingerprint and no newline, and the list of hashed headers.
- **Check:** with `-DEXPECTED=<fingerprint>` and `-DMISMATCH_MARKER=<token>`, it does nothing if they match. Otherwise it prints the marker on its own line and fails.

### Engine build

- `Engine/Source/Core/EngineFingerprint.h` (new) declares `const char* EngineFingerprint();` in `BrightBox3D::Core`. It must be a function: `CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS` does not make data usable from other modules without `dllimport`.
- `Engine/CMakeLists.txt` runs the script in write mode through `add_custom_command`. All outputs go to `${BRIGHT_GENERATED_DIR}/Fingerprint/`, outside `Generated/Engine`, so the fingerprint is not part of its own input. The `.cpp` is added to the `BrightBox3D` target.
- The command depends on the script, the SDK file, the two hashed CMake files, and every hashed header:
  - The header list needs its own `GLOB_RECURSE ... CONFIGURE_DEPENDS`. `BRIGHT_ENGINE_SOURCES` leaves out the other platform's headers, but the script hashes them. Using it would cause a mismatch that no rebuild fixes.
  - The list is also written to a file under `Generated/Fingerprint/` that the command depends on, and that is only rewritten when the list changes. This makes deleting or renaming a header run the command again.
- A `POST_BUILD` step on `BrightBox3D` copies `EngineFingerprint.txt` beside the library, so the file always describes the library next to it.
- `BRIGHT_SDK_FILE_NAME` is now set in `cmake/EnginePackage.cmake`, which is included after `Engine`. Move it to the root `CMakeLists.txt`, before `add_subdirectory(Engine)`.
- `cmake/EnginePackage.cmake` installs `EngineFingerprint.txt` beside the library, and `EngineFingerprint.cmake` and the header list (`EngineHeaders.txt`) into `cmake/`.

### Stamps

| Folder | File | Meaning | Written |
|---|---|---|---|
| Beside the engine library | `EngineFingerprint.txt` | The engine on disk | By the engine build |
| `<Project>/Binaries/` | `EngineFingerprint.txt` | The engine the game module was compiled with | When a compiled module is promoted |
| `<Project>/Cache/Build/` | `EngineFingerprint.txt` | The engine all compiled scripts match | After a successful compile |
| `<Project>/Cache/Build/` | `EngineVersion.txt` | The version the folder was configured with | When the folder is configured |

- `Runtime::EngineStamp` keeps `IsCurrent` and `Write`, but `FileName` becomes `EngineFingerprint.txt` and the content becomes `Core::EngineFingerprint()`. The player and `HotReload::OnProjectOpened` need no logic change.
- `Editor::CompileCache` takes over the version file: a `VersionFileName` constant (`EngineVersion.txt`) and `bool WriteVersion(const std::filesystem::path& buildDirectory)`. `CompileCache::IsCurrent` compares that file instead of calling `EngineStamp`.
- An `EngineVersion.txt` left in an older project's `Binaries/` is ignored and not deleted.

### Compiling (`Editor/Source/HotReload.h/.cpp`)

- `RunCompiler` puts the check first in its command list: `<cmake> -DBRIGHT_SDK=<SdkPath()> -DEXPECTED=<Core::EngineFingerprint()> -DMISMATCH_MARKER=<marker> -P <script>`. `AsyncProcess` stops at the first failing command, so nothing is configured or compiled on a mismatch.
- The marker, the script's file name and the `cmake` folder name are constants in `EditorLayout`. The script is in the `cmake` folder next to `Engine/`, found from `Core::FileSystem::EngineSourceDirectory()`. This works in both the source tree and the portable engine.
- If `EngineStamp::IsCurrent(buildDirectory)` is false, the build command gets `--clean-first`. This recompiles every script and keeps the CMake configuration. The outdated fingerprint is removed first, so a compile that stops halfway never leaves a folder that looks current.
- `FinishCompile` writes `EngineStamp::Write(buildDirectory)` only when the build succeeded, before promoting the module. A cancelled or failed compile therefore cleans again next time.
- When the process fails and its output contains the marker, `FinishCompile` sets `m_isEngineChanged`, the state `Failed` and the status `EngineChanged`. It logs `EngineChangedError` once instead of the compiler output and `GameCodeCompileFailed`, then calls `OnCompileFailed`. `StartCompile` and `OnProjectClosed` reset the flag. `bool IsEngineChanged() const` exposes it.

### Building the game

- `EditorApplication::WriteGame` returns `BuildWithChangedEngine` if `IsEngineChanged()`, before the check for `CompileState::Failed`. Otherwise the user would read that the scripts do not compile.
- `GameBuilder::Build` returns `BuildWithChangedEngine` if `EngineStamp::IsCurrent(Core::FileSystem::ExecutableDirectory())` is false, before the other game code checks and also for projects without scripts. The build copies the engine library and player from disk, so they must match the running editor.

### Texts

| Entry | Text |
|---|---|
| `EditorText::GameModuleOutdated` (changed) | The game code was compiled with another build of the engine and will be compiled again |
| `EditorText::BuildNeedsCompile` (changed) | the game code was compiled with another build of the engine; compile it first |
| `EngineText::PlayerModuleOutdated` (changed) | The game code was compiled with another build of the engine. Open the project in the editor to compile it again |
| `EditorText::EngineChanged` (new, toolbar) | Engine changed |
| `EditorText::EngineChangedError` (new, Terminal) | The engine has changed since this editor was started, so game code cannot be compiled. Rebuild the engine if you edited its source, then restart the editor |
| `EditorText::BuildWithChangedEngine` (new) | the engine has changed since this editor was started; rebuild the engine if you edited its source, then restart the editor |

## 2.3 Decisions

1. **What makes game code outdated?** The contents of the engine headers, the generated headers and the build type. *Rejected:* the built library's contents or all engine source files, because every `.cpp` change would force a recompile although the game code stays compatible.
2. **RapidJSON and the two CMake files are part of the fingerprint.** Engine headers include RapidJSON, and the CMake files set the definitions scripts are compiled with, so both can break compatibility in the same way. This extends decision 1 to everything scripts compile against.
3. **Engine rebuilt while the editor is open:** compiling and building the game are refused, and the user is asked to restart. *Rejected:* leaving it as a known limit.
4. **Headers edited but not built:** also refused, with the same message. The cost is that scripts do not reload while engine headers are being edited. *Rejected:* covering only rebuilt engines.
5. **The compile folder after a fingerprint change:** kept, but all scripts are recompiled. In ArenaDemo this took 1.6 s instead of 1.0 s. *Rejected:* relying on Ninja's dependencies, which miss changed headers with old dates (tested), and discarding the folder, which adds the configure time. A version change still discards it.
6. **Play while game code is outdated:** unchanged. *Rejected:* disabling Play until the code is compiled.
7. **Messages:** one wording, "another build of the engine", for version and header changes. *Rejected:* separate wordings.
8. **Name:** engine fingerprint (`Core::EngineFingerprint`, `EngineFingerprint.txt`). *Rejected:* engine build ID, because not every build gets a new one, and engine interface hash.
9. **One algorithm, in CMake.** The engine build and the editor's check run the same script, so they cannot drift apart. *Rejected:* a second implementation in C++.
10. **File name:** `<name>.spec.md` without a number, following the global workflow.
11. **Portable engines check a shipped header list** (2027-01-01, from the review). `cmake --install` never deletes old files, so searching the folder would refuse every compile after a header was removed or renamed between two installations. A header added to a portable engine is not noticed by itself, but it has no effect until a listed header includes it. *Rejected:* deleting leftover headers while installing, which could remove files the user added.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done.

Baseline before starting: 562 tests in `BrightTests` at bbc4cbb. Before changing code: 560 passed, 2 skipped (`ShaderDumpTests.DumpMetal` and one `FaultGuardTests` case). On the macOS CI runner, `PlayModeFaultTests` fails with an illegal instruction; that is unrelated and not part of this spec.

### A. Fingerprint in the engine build
- [x] A1. Add `cmake/EngineFingerprint.cmake` with the write and check modes from 2.2. Done when running it twice on the same SDK file gives the same value, and check mode fails and prints the marker for another value.
- [x] A2. Add `Engine/Source/Core/EngineFingerprint.h`. Move `BRIGHT_SDK_FILE_NAME` to the root `CMakeLists.txt`. In `Engine/CMakeLists.txt`, add the header list, the custom command, the generated source and the `POST_BUILD` copy. Done when `build/bin/EngineFingerprint.txt` exists, editing, adding, renaming or deleting a header and rebuilding changes it, editing a `.cpp` does not, and a second build with no changes does not relink the engine.
- [x] A3. Install `EngineFingerprint.txt` and `EngineFingerprint.cmake` in `cmake/EnginePackage.cmake`. Done when check mode, run on an installed engine's SDK file, accepts the fingerprint of the source build.
- [x] A4. Add `Tests/Runtime/EngineFingerprintTests.cpp`. It runs the script with `BRIGHT_CMAKE_COMMAND` on a small made-up engine folder and SDK file in a temporary directory. Cover: the same content in two folders gives the same value; changing, adding and renaming a header, and changing the build type, each give another value; a changed `.cpp` and a changed file date do not; check mode accepts a match, and prints the marker and fails on a mismatch. Also check that the `EngineFingerprint.txt` beside the test executable equals `Core::EngineFingerprint()`.

### B. Stamps
- [x] B1. Move the version file into `Editor/Source/CompileCache.h/.cpp` (`VersionFileName`, `WriteVersion`), use it in `IsCurrent`, and call `WriteVersion` from `HotReload::RunCompiler` where the folder is configured. Update `Tests/Editor/CompileCacheTests.cpp` to match.
- [x] B2. Change `Engine/Source/Runtime/EngineStamp.h/.cpp` to the fingerprint and the file name `EngineFingerprint.txt`.
- [x] B3. Change the three existing texts in `Editor/Source/EditorText.cpp` and `Engine/Source/Core/EngineText.cpp`.
- [x] B4. In `Tests/Editor/EditorTests.cpp`, rename `GameCodeFromAnotherEngineVersionIsNotLoadedOrBuilt` to `GameCodeFromAnotherEngineBuildIsNotLoadedOrBuilt` and write another fingerprint instead of `0.0.1`. Add a case where `Binaries/` holds only an `EngineVersion.txt` with the current version: the module must not be loaded or built.

### C. Compiling
- [x] C1. Add the marker, script name and folder constants to `Editor/Source/EditorLayout.h`, and the texts `EngineChanged` and `EngineChangedError` to `Editor/Source/EditorText.h/.cpp`.
- [x] C2. In `Editor/Source/HotReload.h/.cpp`, run the check as the first command and handle a mismatch as described in 2.2, including `IsEngineChanged()` and resetting the flag.
- [x] C3. In the same files, add `--clean-first` when the compile folder's fingerprint is not current, and write that fingerprint after a successful build.

### D. Building the game
- [x] D1. Add `EditorText::BuildWithChangedEngine`. Return it from `EditorApplication::WriteGame` and `GameBuilder::Build` as described in 2.2.

### E. End-to-end tests
- [x] E1. Add tests to `Tests/System/PortableEngineTests.cpp`, using an installed engine in a temporary folder:
  - After a header in the installed engine is edited, `--build` exits with 1, its output contains `EngineChangedError`, and no game is written. After the edit is undone, `--build` succeeds.
  - After another value is written to the installed `EngineFingerprint.txt`, `--build` exits with 1 and its output contains `BuildWithChangedEngine`.
  - After another value is written to the fingerprints in the project's `Binaries/` and `Cache/Build/`, `--build` succeeds, every script's object file is newer than before, and both fingerprints are current again. The CMake configuration is kept.
  - With another value in `Binaries/`, `BrightPlayer --project` exits with 1, reports `PlayerModuleOutdated` and does not load the module.

### F. Documentation
- [x] F1. Update the `EngineStamp` entry in section 17.7 of `specs/shared/SPEC.md` to describe the fingerprint, the refused compile and the full recompile.
- [x] F2. Add `EngineFingerprint.cmake` to the `cmake/` row of the repository layout table in `CLAUDE.md`.

### G. Review findings
- [x] G1. Write, install and use the header list as described in 2.2, in `cmake/EngineFingerprint.cmake`, `cmake/EnginePackage.cmake`, `CMakeLists.txt` and `Engine/CMakeLists.txt`.
- [x] G2. Test the list in a folder with brackets, including leftover, changed and missing headers (`EngineFingerprintTests.cpp`), and a second installation over a folder with a removed header (`PortableEngineTests.cpp`).

### Z. Wrap-up
- [x] Z1. Full build without new warnings, then the full `BrightTests` run, using the commands in `CLAUDE.md`. Compare the result with the baseline.
- [x] Z2. Manual check with a temporary copy of `Samples/ArenaDemo`:
  1. Repeat the steps in Part 1. The player must refuse the old module instead of crashing. Opening the project in the editor must recompile it, and the player must then run.
  2. With the editor open, edit an engine header and compile. Take a screenshot of the refusal in the toolbar and Terminal.
  3. Undo all engine edits and check that `git status` shows only the intended changes.
- [ ] ~~Z3. Check that the Windows job passes on the pull request, since the exported function and the generated source cannot be checked on macOS.~~ Not done: the user dropped CI on 2027-01-01, before the Windows job had finished. This change has not been built or tested on Windows.
