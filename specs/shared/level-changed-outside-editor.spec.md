# Level changed outside the editor — Spec

**Type:** bug fix
**Status:** in progress
**Last updated:** 2027-01-02

# Part 1 — Business logic and usage

A `git pull`, an AI agent or a text editor changes a file of the Level that is open in the editor. The editor notices the file, but not that it belongs to the open Level: it keeps showing the old content, and the next save writes that old content over the new file, even when nothing was edited.

To reproduce: open a project, change an object's name in the Level's `.collection` file from outside, press Save. The change is gone.

- **Users:** everyone whose project files change while the editor is open, above all developers working with AI agents and git.
- **Usage:**
  - **Nothing unsaved:** the Level is reloaded from disk by itself and the log says so.
  - **Unsaved changes:** a dialog asks which version to keep.
    - **Load From Disk** drops the unsaved changes and loads the files.
    - **Keep Mine** keeps the Level as it is in the editor. The files on disk are replaced at the next save, not before.
    - Until one is chosen, neither the Level in the editor nor the files change.
- **Rules:**
  - The files of a Level are its `.level` file and the files of all its collections. A change is a file that is not the one the editor last read or wrote, or that was deleted, or that came back.
  - A save never writes over a changed file. It writes nothing at all, logs an error, and the same dialog or reload follows. This also holds when the change is so recent that the editor hasn't noticed it yet.
  - A save writes only the collections that have unsaved changes, and the `.level` file.
  - The editor's own saves, and renaming or moving a file, are not changes.
  - **PlayMode and the object editor:** the Level is left alone while PlayMode runs or a Variant or Template is being edited. The reload or the question comes when that ends.
  - **While the user drags something or types in a field,** the reload or the question waits until they are done.
  - **Automated runs:** nobody can answer. Without unsaved changes the Level is reloaded as usual. With unsaved changes nothing is reloaded, asked or written, and an error is logged, so the run fails.
  - **Files that can't be read,** for example because they are half written: an unreadable `.level` file leaves the Level in the editor as it is, and the next change of the file is tried again. An unreadable collection shows as unreadable, as when opening the Level, and comes back with the next change.
  - **Recovery:** unsaved changes restored after a crash remember which files they were based on, so files that changed in the meantime are noticed at the save.
  - Reloading clears the undo history and the selection, like opening a Level does.
- **Out of scope:**
  - Merging the two versions: git does that better.
  - A deleted `.level` file: the Level stays open and saving it fails, as before.
  - Variants and Templates that change on disk while they are open in the object editor: a separate case with its own save.

# Part 2 — Technical details

## 2.1 Tools and libraries

No new dependencies.

## 2.2 Structure

- `Engine/Source/Level/LevelFileStamps.h/.cpp` (new): owned by `Level`. Remembers the `Assets::FileStamp` (time and size) of each file the Level was read from or written to. `Remember(asset)` takes the stamp of the asset record, which is the version `LoadAsset` returns. `IsChanged(asset)` compares it with the file on disk. An asset without a record has an empty stamp, so deleted and returning files are changes too.
- `LevelSerializer`:
  - `LoadLevel` and `LoadCollectionInto` remember the stamps, also when a file can't be read. `SaveLevel` and `SaveCollection` remember them after writing.
  - `IsChangedOnDisk(level)` is true when any file of the Level changed.
  - `SaveLevel` and `SaveCollection` refuse to write over a changed file.
  - `SaveLevel` writes only collections with unsaved changes. `SaveScope` is removed, nothing needs the other behavior.
- `AssetDatabase::ReadStamp` becomes public.
- `LevelService`: `IsChangedOnDisk`, `ReloadLevel`, and `KeepEditedLevel`, which accepts the files on disk as seen and marks the changed collections as unsaved, so the next save replaces them. `SaveLevel` reports a changed Level and refreshes the asset database, so the dialog follows at once.
- `Editor/Source/LevelConflictDialog.h/.cpp` (new): `Update` runs when the asset database has a new revision and decides between reloading, asking and reporting. Built like `UnsavedChangesDialog`. `EditorApplication` owns it.
- `RecoveryService` writes and restores the stamps.

## 2.3 Decisions

1. **How is a change recognized?** By time and size of the file, compared with the version the Level was read from. `AssetRecord::contentVersion` also counts the editor's own saves and renames, and file watcher events can't be told apart from the editor's own writes.
2. **Where are the stamps kept?** In the Level, by asset. They survive removing a collection and undoing that.
3. **Where is a save refused?** In `LevelSerializer`, so every way of saving is covered, including removing a collection that has unsaved changes.
4. **Ask per file or per Level?** Per Level. Mixing collections of two versions can give a Level that neither side made.
5. **Does Keep Mine save at once?** No. Saving stays the user's action, and the files are still there if they change their mind.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done.

### A. Engine
- [x] A1. Make `AssetDatabase::ReadStamp` public and add `LevelFileStamps`, owned by `Level`.
- [x] A2. Remember stamps when loading and saving, add `IsChangedOnDisk`, refuse to save over changed files, save only unsaved collections and remove `SaveScope`.

### B. Editor
- [x] B1. `LevelService`: `IsChangedOnDisk`, `ReloadLevel`, `KeepEditedLevel`, and the refused save.
- [x] B2. `LevelConflictDialog` with its texts, updated and drawn by `EditorApplication`.
- [x] B3. `RecoveryService` keeps the stamps.
- [x] B4. `Tests/Editor/LevelConflictTests.cpp`: reload without unsaved changes, both answers with unsaved changes, refused saves, own saves, PlayMode, object editor, automated runs, deleted collection, unreadable Level file, recovery, clean collections aren't rewritten.

### Z. Wrap-up
- [x] Z1. Full test run.
- [x] Z2. Screenshot of the dialog from a hidden run.
