# Spec 0020: A Variant or Template keeps one root

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

Nothing made or moved while editing a Variant or Template is lost when it is saved.

## 2. Current state

A Variant or Template file stores exactly one root object. While one is open, the editor still allows more:

- Creating an object, light, sprite, tilemap or model without a parent adds a second root. `LevelObjectEditService::SaveLevelObjectEditor` saves only the first root, reports success and clears the unsaved mark. The new object is gone when the asset is opened again.
- Dragging a child onto the collection row, or beside the root with Alt, makes it a root. When it lands before the old root, the asset is replaced by that child.

## 3. Design

While a Variant or Template is open, "no parent" means its root.

| Action | Result |
|---|---|
| Create or place anything without a parent (`ObjectEditService`) | Becomes a child of the root |
| Drop a child onto the collection row | Moves to the end of the root's children |
| Alt-drop a child beside the root | Becomes a child of the root at that position |
| Move the root itself | Nothing happens |

`LevelObjectEditService::GetEditedRoot` returns the root, or `nullptr` when no asset is being edited. Saving and recovery use the same function. `ObjectEditService::ResolveParent` applies the rule to every creation path and to `Reparent`. Undo and redo store the resolved parent, so they need no change. Levels are not affected.

## 4. Tests

`EditorTests`: every creation path while editing a Variant, saving and opening it again; moving a child to the top; moving the root; undo of a creation.
