# Variant overrides lost on open — Spec

**Type:** bug fix
**Status:** in progress
**Last updated:** 2027-01-02

# Part 1 — Business logic and usage

Values changed on a placed Variant are lost when they belong to a script. Reopening the project shows the Variant's own value again, and the next save removes the change from the Level file.

To reproduce: place a Variant that has a script component, change one of the component's values on the placed copy, save, close the project and open it again.

It happens because the startup Level opens before the game module is loaded. At that moment the script's class is unknown, so a placeholder that only keeps the Variant's data takes its place. The changed value has no property to go to and is ignored. Saving then skips placeholders, so the change is gone from the file too.

- **Users:** everyone who places Variants with scripts.
- **Usage:** nothing new to learn. Changed values are still there after reopening. When the scripts don't compile, or a script was deleted, the placeholder in the Inspector keeps the changed values as well, and they come back with the class.
- **Rules:**
  - When the project has a game module built by this engine, it is loaded before the startup Level opens.
  - A changed value or enabled state of an unknown class is kept and written back unchanged on every save. This counts for script components and for objects whose own class is a script.
  - When the class exists again, the object gets the changed values.
  - References from a script of a placed or duplicated Variant to the Variant's own objects lead to the copy's own objects, also when the class was unknown while the Level opened.
- **Out of scope:**
  - Changed values that target something the Variant no longer has, such as a removed component or a renamed property. They are dropped, as before.
  - Changed values inside a nested Variant whose file is missing.
  - Applying changes of an unknown class to the Variant. They stay changes of the placed copy until the class is back.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies.

## 2.2 Structure

- `Editor/Source/Services/ProjectService.h/.cpp`: a new `OnProjectOpened` callback, called in `OpenProject` right before `OpenStartupLevel`.
- `Editor/Source/EditorApplication.cpp`: connects it to `HotReload::OnProjectOpened`. `ProjectSession::Open` no longer calls that itself.
- `Engine/Source/Level/LevelOverrides.cpp`: a placeholder (`MissingComponent`, or a `LevelObject` with a missing type) already holds its class's properties as JSON.
  - Applying an override to a placeholder sets that property in its JSON.
  - Finding overrides compares the JSON of the placed placeholder with the JSON of the Variant's placeholder, one property at a time, and the enabled state as for any component.
- `Engine/Source/Level/MissingData.h/.cpp` (new): reads and writes that JSON for both kinds of placeholder.
- `Engine/Source/Level/ReferenceMapping.h/.cpp`: object references inside the JSON are translated where those of known classes are: from the Variant's ids to the copy's when it is placed, and back when overrides are compared.

## 2.3 Decisions

1. **Where are changed values of an unknown class kept?** In the placeholder's JSON. `ObjectReplacer` already builds the returning object from it, and it also covers a class that disappears while the Level is open. Rejected: a separate list of unapplied overrides on each object, which every reload, copy and save would have to carry.
2. **How is the module loaded first?** With a callback on `ProjectService`, the way `HotReload` reports to the editor. Rejected: moving `OpenStartupLevel` out of `OpenProject`, because every other caller relies on an open Level.
3. **What if a property isn't in the Variant's data, for example because it is newer than the Variant's file?** It counts as changed. Keeping a value that turns out to equal the default is harmless, because the comparison is exact again once the class is back. Dropping it could lose work.
4. **How are references found in the JSON without the class?** (2027-01-02) Any text that is the id of an object in the same Variant is one. Ids are random 128-bit numbers, so other text doesn't match by accident. Rejected: translating references once the class is back, because by then the Variant's ids and the ids of placed objects can't be told apart.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done.

### A. Keep overrides of unknown classes
- [x] A1. Failing tests in `Tests/Level/VariantTests.cpp`: overrides of an unknown component and of an unknown object class are written back unchanged, and reach the object when the class returns.
- [x] A2. Apply and find overrides of placeholders in `Engine/Source/Level/LevelOverrides.cpp`.

### B. Load the game module first
- [x] B1. Failing test in `Tests/System/AutomatedRunTests.cpp`: the editor opens a compiled project whose startup Level uses a script component without reporting a missing class.
- [x] B2. Add `ProjectService::OnProjectOpened` and connect it in `EditorApplication.cpp`.

### C. References of unknown classes
- [x] C1. Failing test in `Tests/Level/ObjectReferenceTests.cpp`: references of a placed and a duplicated Variant lead to their own objects when the class returns.
- [x] C2. Translate references in placeholder data in `ReferenceMapping`, with the JSON access moved to `MissingData`.

### Z. Wrap-up
- [x] Z1. Full run of `DeimosTests`.
