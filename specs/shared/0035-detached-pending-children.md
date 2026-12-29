# Spec 0035: A destroyed child stays destroyed after it is detached

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

`Destroy()` removes an object and everything below it at the end of the frame, also when the hierarchy changes before then.

## 2. Current state

`Level::DestroyObject` marks the whole hierarchy as pending but queues only its root. When a marked child gets another parent in the same frame, nothing leads to it any more. It stays in the Level, disabled, until the Level closes, and calling `Destroy()` on it does nothing.

## 3. Design

- `LevelObject::SetParent` calls `Level::QueueIfPendingDestroy`. A marked object that is not in the queue yet is added to it.
- `TopmostPendingDestroy` already skips queued objects below another queued one, so moving a child inside the dying hierarchy changes nothing.
- An unmarked object attached to a dying parent still dies with it.

## 4. Tests

`LevelTests`: a child detached to the root, and one moved to a living parent, are destroyed with one `OnDisable` and one `OnDestroy`. A child moved inside the dying hierarchy is destroyed once.
