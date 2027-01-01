# Rename to DeimosForge — Spec

**Type:** feature
**Status:** in progress
**Last updated:** 2027-01-01

# Part 1 — Business logic and usage

The engine is renamed from BrightBox3D to DeimosForge. The new name applies to the engine, its C++ namespace, its macros, programs, build files, project files, settings folder and documentation, and to the GitHub repository. Nothing has been released under the old name, so no compatibility with it is kept.

- **Users:** everyone who builds the engine, makes a game with it or works on its code.
- **Usage:**
  - The editor shows `DeimosForge` in its window title, on the launcher and in its log and error messages.
  - The programs are `DeimosEditor`, `DeimosPlayer`, `DeimosHeaderTool` and `DeimosTests`. The engine library is `libDeimosForge.dylib` on macOS and `DeimosForge.dll` on Windows.
  - Game scripts use the namespace `DeimosForge` and the macros `DeimosClass`, `DeimosBody`, `DeimosProperty`, `DeimosUIProperty`, `DeimosEnum` and `DeimosAssert`. New scripts and projects made in the editor use them from the start.
  - A project is a folder with a `Project.deimosproject` file. New projects go to `~/DeimosForgeProjects` by default.
  - The editor keeps its per-user settings in `~/.deimosforge`.
- **Rules:**
  - The two sample projects are converted as part of this work.
  - Any other project made with the old name is not converted. The editor treats a folder with only `Project.bbproject` like any folder without a project. Such a project has to be changed by hand: the project file name, the namespace, the macros, and its generated `CMakeLists.txt`, which must be deleted so the editor writes a new one.
  - Settings start fresh. The editor never reads, moves or deletes `~/.brightbox3d`.
  - The engine version stays `0.2.0`.
  - Nothing behaves differently apart from the names.
- **Out of scope:**
  - Converting old projects, or a message about them: no projects exist besides the samples.
  - Copying the old user settings: the user chose to start fresh.
  - Finished specs: they describe the code as it was when their work finished.
  - Commit messages and other Git history.
  - A logo, an icon or any other design work: the engine has none today.
  - Renaming the local folder on the user's Mac as part of the implementation. The user does it later, with the steps in 2.5.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies. The renaming itself is done with a throwaway script, which is not committed. The GitHub repository is renamed with `gh`.

## 2.2 Names

| Old | New | Examples |
|---|---|---|
| `BrightBox3D` | `DeimosForge` | Namespace, CMake project and library target, `EngineName`, `EngineModuleName`, `DeimosForgeSDK.cmake`, `DeimosForgeProjects`, the release package and title, test image names |
| `brightbox3d` | `deimosforge` | `~/.deimosforge`, the GitHub repository |
| `Bright` followed by a capital letter | `Deimos` | `DeimosClass`, `DeimosEditor`, `DeimosEditorCore`, `DeimosStb`, `DeimosNoBuild`, `DeimosGame.cmake`, the install component `DeimosEngine` |
| `BRIGHT_` | `DEIMOS_` | `DEIMOS_SDK`, `DEIMOS_SLOT_VIEW_CONSTANTS`, `DEIMOS_EXPORT_SAMPLE`, `DEIMOS_TEST_OUTPUT` |
| `bright_` | `deimos_` | `deimos_add_game_module`, `deimos_generate_reflection` |
| `.bbproject` | `.deimosproject` | `Project.deimosproject` |
| `"Bright"` as a player name in `Tests/Reflection/ReflectionTests.cpp` and `Tests/UI/UITestTypes.h` | `"Deimos"` | Test data, changed so that a search for the old name finds nothing |

The rules are applied in the order of the table, so `BrightBox3D` is replaced before the `Bright` prefix.

Words that only contain "bright" stay: `brightness`, `BrightnessAt`, `accentBright`.

## 2.3 Structure

The old name appears in about 820 tracked files. Redo the inventory at the start, because other work is merged first.

**Files and folders to rename with `git mv`:**

| Old | New |
|---|---|
| `Tools/BrightHeaderTool/` | `Tools/DeimosHeaderTool/` |
| `cmake/BrightExecutable.cmake` | `cmake/DeimosExecutable.cmake` |
| `cmake/BrightGame.cmake` | `cmake/DeimosGame.cmake` |
| `cmake/BrightReflection.cmake` | `cmake/DeimosReflection.cmake` |
| `Samples/ArenaDemo/Project.bbproject` | `Samples/ArenaDemo/Project.deimosproject` |
| `Samples/PlatformerDemo/Project.bbproject` | `Samples/PlatformerDemo/Project.deimosproject` |

**Places where a name reaches a user, a file or another tool:**

- `Engine/Source/Core/EngineInfo.h`: `EngineName` and `EngineModuleName`. `BuildLayout::EngineLibraryName` follows `EngineModuleName`, and `DEIMOS_MODULE_NAME` in `Engine/CMakeLists.txt` must have the same value.
- `Engine/Source/Runtime/ProjectLayout.h`: `ProjectFileName`.
- `Engine/Source/Runtime/ProjectTemplates.h`: `GeneratedMarker` becomes `deimos_add_game_module`, matching `GameCMakeLists.txt.in` in the engine's content templates.
- `Editor/Source/EditorLayout.h`: `UserSettingsFolder`, `SdkFileName` and `SdkVariable`. The last two must match `cmake/EnginePackage.cmake` and `cmake/DeimosGame.cmake`.
- `Editor/Source/ProjectLauncher.cpp`: `DefaultProjectsFolder`.
- `Editor/Content/ScriptTemplates/` and `Editor/Content/AssetTemplates/Screen.screen.xml`: starter content.
- `Tools/DeimosHeaderTool/MacroNames.h` and `Generator.cpp`: the macros it looks for and the namespace it writes into generated code.
- `Engine/Content/Shaders/`: the slot names and register macros shared by HLSL and C++.
- `.github/workflows/ci.yml` and `release.yml`: program names, package name, install component and release title.

Saved levels, collections, variants and other assets store class names without a namespace, so they need no change.

**Documents:**

- `README.md` and `CLAUDE.md` get the new names.
- `specs/shared/SPEC.md` gets the new names, because it describes the current engine. Requirement R8 becomes "Engine macros/attributes use the `Deimos` prefix. Engine classes are unprefixed, inside `DeimosForge::<Module>` namespaces." §17 gets an entry saying that the engine was called BrightBox3D until this change, with a reference to this spec. That entry is the only place in `SPEC.md` with the old name.
- Specs that are not finished when the work starts get the new names. Today that is only `0032-portable-cmake-on-macos.md`; 0008, 0009, 0011 and 0033 do not mention the old one.
- Specs marked `done` or `implemented` stay as they are.

## 2.4 Order of work and the GitHub repository

1. Implementation starts only after the pull requests of `fix/macos-fault-handling` and `fix/engine-rebuild-detection` are merged. `origin/main` is then merged into `feature/deimosforge-rename` before anything is renamed.
2. If anything else is merged into `main` while this pull request is open, merge `origin/main` and run the inventory search again, since new code arrives with the old names.
3. After this pull request is merged, the sub-session that did the work renames the GitHub repository, once the user gives the go-ahead and no other sub-session has open work:

   ```bash
   gh repo rename deimosforge --repo Edgars-Skrabins/brightbox3d --yes
   ```

   Then it points the local repository to the new address. All worktrees share this setting, so it is done once:

   ```bash
   git remote set-url origin https://github.com/Edgars-Skrabins/deimosforge.git
   ```

   It checks the result with `git fetch origin` and `gh repo view`. GitHub redirects the old address, so other clones keep working. The redirect ends if a new repository named `brightbox3d` is ever created on the account.

## 2.5 Steps for the user after the merge

**Generated files in the main checkout.** They were made with the old name and are ignored by Git, so merging does not replace them. `Samples/ArenaDemo/CMakeLists.txt` matters most: the editor no longer recognises it as its own, leaves it untouched, and the scripts do not compile. From the project folder:

```bash
rm -rf build Samples/*/CMakeLists.txt Samples/*/Build Samples/*/Binaries Samples/*/Cache
```

Then configure and build as the README describes.

**The local folder**, whenever it suits, with no Claude session, editor or terminal using it:

1. Remove worktrees that are no longer needed with `git worktree remove <folder>`.
2. Rename the folder:

   ```bash
   mv ~/SoftwareDevelopment/brightbox3d ~/SoftwareDevelopment/deimosforge
   ```

3. Move Claude's memory and history for the project:

   ```bash
   mv ~/.claude/projects/-Users-edgarsskrabins-SoftwareDevelopment-brightbox3d ~/.claude/projects/-Users-edgarsskrabins-SoftwareDevelopment-deimosforge
   ```

4. If worktrees remain, run this in the renamed folder:

   ```bash
   git worktree repair .claude/worktrees/*
   ```

5. Delete `build/` and build again, because CMake stores full paths.
6. Open the renamed folder in the Claude app as a new project folder.

The old `~/.brightbox3d` folder can be deleted at any time.

## 2.6 Decisions

1. **What is the new name?** `DeimosForge`, and `deimosforge` for the GitHub repository. Decided by the user.
2. **What replaces the `Bright` prefix?** `Deimos`, in every form (`Deimos`, `DEIMOS_`, `deimos_`), so no part of the old name is left. Rejected: `Forge` (too generic, more likely to clash), `DeimosForge` (long macros in every script), keeping `Bright` (leaves half of the old name).
3. **What is the project file called?** `Project.deimosproject`, which shows which engine it belongs to. Rejected: `.dfproject` and keeping `.bbproject`.
4. **What happens to existing projects?** Only the samples are converted, because no other projects are known and nothing was released. Rejected: an automatic upgrade with version 0.3.0, and a message about old projects. Both keep the old names in the engine.
5. **What happens to the user settings?** They start fresh in `~/.deimosforge`. Rejected: moving them automatically, or copying them once by hand.
6. **Do finished specs change?** No, they are a record of their time. `SPEC.md` and unfinished specs change. Rejected: renaming in all specs.
7. **When does the implementation start?** After the two other branches are merged, to avoid conflicts in hundreds of files. Rejected: starting right away.
8. **When is the GitHub repository renamed?** Right after this pull request is merged, by the sub-session, on the user's go-ahead. Rejected: before the implementation, or by the user.
9. **Is the local folder renamed?** Yes, later and by the user, because sessions, worktrees and Claude's memory depend on its path. Rejected: keeping the old folder name.
10. **Is the spec numbered like the older ones?** No, it is `deimosforge-rename.spec.md`. Rejected: number 0053, which another session could pick too.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done. Every block ends with a build and passing tests, and is committed and pushed.

Baseline before starting: 571 tests at 62be46e on macOS: 569 passed, 2 skipped (`ShaderDumpTests.DumpMetal` and one `FaultGuardTests.ContainsTheFaultEveryTime` case), 0 failed.

### A. Preparation
- [x] A1. Confirm that the pull requests of `fix/macos-fault-handling` and `fix/engine-rebuild-detection` are merged, then merge `origin/main` into `feature/deimosforge-rename`. If either is still open, stop and report it.
- [x] A2. Configure and build in the worktree, run `BrightTests`, and write the numbers of passed, skipped and failed tests into the baseline line above. Any failure here exists before the rename and is reported, not fixed.
- [x] A3. Redo the inventory of old names in file contents and file names with a case-insensitive search for `bright` and `bbproject`. Add any form that the table in 2.2 does not cover to this spec. If the new name for it does not follow from the table, ask the user.

### B. Engine name and namespace
- [x] B1. Replace `BrightBox3D` with `DeimosForge` and `brightbox3d` with `deimosforge` in all tracked files except `specs/`, `README.md` and `CLAUDE.md`. This covers the namespace, `EngineInfo.h`, `EditorLayout.h`, `ProjectLauncher.cpp`, the CMake project, target and SDK file, the header tool's output, the starter content, the samples, the tests and `release.yml`.
- [ ] B2. Build from an empty build folder and run the full test suite. The result matches the baseline.

### C. The `Bright` prefix
- [ ] C1. Rename `Tools/BrightHeaderTool/` and the three `cmake/Bright*.cmake` files as listed in 2.3, with `git mv`.
- [ ] C2. Replace the `Bright` prefix, `BRIGHT_` and `bright_` in the same files as B1, and change the two test values listed in 2.2. `brightness`, `BrightnessAt` and `accentBright` stay.
- [ ] C3. Check the names that must match across files: `SdkVariable` and `SdkFileName` with `EnginePackage.cmake` and `DeimosGame.cmake`, `GeneratedMarker` with the game `CMakeLists.txt` template, `MacroNames.h` with the macros in `Engine/Source/Reflection/`, and the program names in `ci.yml` and `release.yml` with the CMake targets.
- [ ] C4. Build from an empty build folder and run `DeimosTests`. The result matches the baseline.

### D. Project file
- [ ] D1. Rename both sample project files to `Project.deimosproject` with `git mv` and change `ProjectFileName` in `Engine/Source/Runtime/ProjectLayout.h`.
- [ ] D2. Build and run `DeimosTests`, including the system tests that build and run both samples. The result matches the baseline.

### E. Documents
- [ ] E1. Update `README.md` and `CLAUDE.md` with the new names, paths and commands.
- [ ] E2. Update `specs/shared/SPEC.md` as described in 2.3: the names, requirement R8 and the new entry in §17.
- [ ] E3. Update the names in the specs that are not finished, and leave the finished ones unchanged.

### Z. Wrap-up
- [ ] Z1. Search all tracked files and file names, ignoring case, for `bright` and `bbproject`. Only these may remain: `brightness`, `BrightnessAt`, `accentBright`, finished specs, the history entry in `SPEC.md` and this spec.
- [ ] Z2. Search the generated output for the old name: `build/Generated`, the file names in `build/bin`, the text inside the built library and programs (`strings`), and a portable engine folder made with `cmake --install build --prefix <folder> --component DeimosEngine`. The path of the local folder `brightbox3d` may still appear.
- [ ] Z3. Create a 3D and a 2D project in a temporary folder with `DeimosEditor --create-project`. Check that each has `Project.deimosproject` and a `CMakeLists.txt` with the new names, and no old name anywhere. Build the 3D project with `--build`.
- [ ] Z4. Take screenshots of the launcher and of the editor with `Samples/ArenaDemo` open, and check that they show the new name. Check that the editor created `~/.deimosforge` and left `~/.brightbox3d` unchanged.
- [ ] Z5. Run the full `DeimosTests` suite once more and check that CI passes on macOS and Windows. A CI failure that `main` also has is reported, not fixed here.

### After the merge
- [ ] M1. On the user's go-ahead, rename the GitHub repository and update the remote address as described in 2.4. These two M tasks happen after the spec is marked `done`, and are reported to the user instead of being committed.
- [ ] M2. Give the user the steps in 2.5.
