# Spec 0021: Duplicated Levels own their collections

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

Editing a duplicated Level never changes the original.

## 2. Current state

A `.level` file stores only settings and the GUIDs of its Level Collections; the objects are in the collection files. **Duplicate** in the Assets panel copies the `.level` file alone, so both Levels point to the same collections. An object added to the copy appears in the original after saving. Duplicating a folder has the same effect: the collections inside it are copied, but the copied Level still points to the old ones.

## 3. Design

`Level::LevelSerializer::DuplicateAsset(guid)` wraps `AssetDatabase::DuplicateAsset`, which stays unaware of Levels (`Assets` may not depend on `Level`). After the copy it goes through every copied Level and replaces each collection:

| Collection of the copied Level | The copy uses |
|---|---|
| Was copied along with its folder | The copy in the new folder |
| Anywhere else | A new duplicate beside the original collection. Levels copied together that shared a collection share its duplicate |
| Missing from the project | The same GUID, so it works again when the file returns |
| Could not be duplicated | Removed from the copy; the failure is logged. The original is never shared |

`AssetActions::Duplicate` calls the new function. All other asset types behave as before. Copies made outside the editor (in the file browser) still share collections.

## 4. Tests

`EditorTests`: a duplicated Level is independent of the original; a duplicated folder uses its own copied collections; missing collections stay listed.
