# Spec 0022: Redoing the removal of a collection saves it

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

Removing a Level Collection never loses its objects, also when the removal is redone.

## 2. Current state

`CollectionEditService::Remove` saves a collection with unsaved changes before it leaves the Level. Redo runs only `CollectionExistenceCommand::Remove`, which does not save. To reproduce: add an object to a collection, remove the collection, undo both steps, save, redo both, save. The file on disk no longer has the object, and adding the collection back shows it without the object.

## 3. Design

- `CollectionExistenceCommand::Remove` saves unsaved changes first when the command stands for a removal (`ExistenceChange::Deleted`). `SaveUnsaved` is shared with `CollectionEditService::Remove`.
- When saving fails, the first removal is refused, as today. A redo still removes the collection, so later steps stay valid, and logs the failure. Its objects and its unsaved mark stay in the undo step.
- Undoing the creation of a collection keeps working as today: its file stays and is not rewritten.
- Unreadable collections are never written.

## 4. Tests

`EditorTests`: the sequence above keeps the object.
