# Script subsystem reload — Spec

**Type:** bug fix
**Status:** in progress
**Last updated:** 2027-01-02

# Part 1 — Business logic and usage

A Level subsystem written as a script breaks the editor on the next compile: it hangs or crashes as soon as the new scripts are loaded.

To reproduce: add a script class derived from `Level::LevelSubsystem`, register it with `LevelSubsystemRegistry::Register`, compile, open a Level and compile again.

It happens because unloading the scripts leaves two things behind that belong to the old code. The registry still holds the function that creates the subsystem, and every open Level still holds the subsystem itself. Registering the class again replaces the old function, which calls code that is gone. That happens while the registry is locked, so when the fault is caught the lock stays taken and the next use of the registry waits forever.

- **Users:** everyone who writes a Level subsystem as a script.
- **Usage:** nothing new to learn. Subsystems follow the same reload rules as other script objects.
- **Rules:**
  - After a reload, every Level that had the subsystem has it again, built from the new code.
  - Its properties keep their values, pointers carried with `CarryReferences` keep leading to their objects, and every other member starts at its default.
  - Before a reload the old subsystem gets `OnComponentRemoved` for every component of the Level. Afterwards the new one gets `OnComponentAdded` for every component. A list of components kept by a subsystem is therefore right again without extra work.
  - `OnGameStart` and `OnGameEnd` don't run for a reload, as for other objects.
  - When the class is gone after the reload, the subsystem is removed from the Level with the existing warning.
- **Out of scope:**
  - Adding a newly written subsystem to Levels that are already open. Levels opened later and PlayMode have it.
  - Bringing a subsystem back after a reload that fails following a crash in the scripts. It is removed with the warning until the next successful compile and reopening of the Level.
  - Timers of a subsystem. All timers are dropped on a reload already.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies.

## 2.2 Structure

- `Engine/Source/Level/LevelSubsystem.h/.cpp`: `LevelSubsystemRegistry::UnregisterModule` removes every registration of a module, and `Create` builds one subsystem by its class name.
- `Engine/Source/Runtime/GameModule.cpp`: `UnloadLibrary` calls `UnregisterModule` before the library goes away, in place of the loop that did this only for a library that stays loaded. A library that fails to start loses its registrations too.
- `Engine/Source/Level/ObjectReplacer.h/.cpp`: `ReplacementBatch` gets a list of subsystems. They use the existing `ReplacedEngineObject` record. They are taken out before the objects of a Level and put back after them.
- `Engine/Source/Level/LevelReplacement.cpp`: releasing and installing a subsystem, and telling one subsystem about all components.

## 2.3 Decisions

1. **Recreate the subsystem or drop it until the Level is opened again?** Recreate it. A reload during PlayMode would otherwise leave the running game without it.
2. **How does a subsystem find its components after a reload?** It gets the same calls as when the Level closes and opens. Rejected: carrying its lists over, because the new code may keep them differently and every subsystem would need a `CarryReferences`.
3. **When is it taken out and put back?** Out before the objects, back after them, so it never sees a Level that is half replaced and gets each call exactly once per component.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done.

### A. Registry
- [ ] A1. Failing test in `Tests/Editor/EditorTests.cpp`: a project with a script subsystem compiles twice, and the open Level has the subsystem with its value and components after the second compile.
- [ ] A2. Add `UnregisterModule` and `Create` to `LevelSubsystemRegistry` and call `UnregisterModule` in `GameModule`.

### B. Subsystems of open Levels
- [ ] B1. Tests in `Tests/Level/LevelTests.cpp`: a replaced subsystem keeps its properties, carried pointers and place, gets each component once, and is removed when its class is gone.
- [ ] B2. Take subsystems out and put them back in `ObjectReplacer` and `LevelReplacement.cpp`.

### Z. Wrap-up
- [ ] Z1. Full run of `DeimosTests`.
