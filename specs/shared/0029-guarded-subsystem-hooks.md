# Spec 0029: Errors in level subsystem hooks are contained

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

An exception or memory fault in any `LevelSubsystem` hook is reported and contained like one in any other game callback.

## 2. Current state

`Level` calls `OnPreFixedUpdate`, `OnComponentAdded` and `OnComponentRemoved` directly. Games can register their own subsystems, so an exception there leaves the level half updated and a fault is reported without naming the subsystem. While editing, `OnComponentAdded` runs outside every guard and can close the editor.

`OnObjectTransformChanged` is declared but never called, so it is not affected.

## 3. Design

- `GameCallback` gets `PreFixedUpdate`, `ComponentAdded` and `ComponentRemoved`.
- `Level::NotifyComponentAdded` and `Level::NotifyComponentRemoved` replace the repeated loops over the subsystems. They and `Level::Tick` call the hooks through `GameCall::Invoke`.
- A failed subsystem gets no further calls, except `OnComponentRemoved`, which still runs so that it can drop its pointers to the component.
- PlayMode plays a copy of the Level with new subsystems, so a subsystem that failed while editing works again there.

## 4. Tests

`GameErrorTests`: for each hook, an exception and a memory fault are reported with the hook and the subsystem's type, and the other objects keep updating.
