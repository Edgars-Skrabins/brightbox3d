# Spec 0037: Nothing keeps a destroyed parent

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

No object points to a parent that has been deleted, and every object is destroyed once.

## 2. Current state

`DestroyLateChildren` finds children attached while `OnDestroy` runs. After it, `FinalizeDestroy` still calls game code: `GameModeBase::OnPlayableDestroyed` through `OnObjectDestroyed`, and `LevelSubsystem::OnComponentRemoved`. A child attached to a dying object there keeps a pointer to a deleted parent, and the next transform update reads freed memory.

An object moved below another dying object during `OnDestroy` can also be visited twice: through its new parent and as a root of its own. It gets every callback twice.

## 3. Design

- The objects being destroyed are collected in a `DestroyOrder`: the list and a set. `DestroyRecursive` skips an object that is already in the set.
- `FinalizeDestroy` first notifies about every object and component, then takes the hierarchy apart. No game code runs between the two.
- A child found at that point becomes a root of its collection at the same world transform, and is destroyed with the next flush. It gets its normal callbacks and cannot start an endless loop.

## 4. Tests

- `LevelTests`: a child attached during `OnObjectDestroyed` leaves no object behind after the next update and has no parent in between.
- `LevelTests`: an object moved below a dying sibling during `OnDestroy` gets one `OnDestroy`.
