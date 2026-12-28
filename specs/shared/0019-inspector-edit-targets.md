# Spec 0019: Inspector edits stay with their target

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

A value typed or dragged in the Inspector changes only the object it was entered for, and is one undo step, also when the user clicks another object while the field is still active.

## 2. Current state

Reproduced in the editor with the sample project:

- Type a name for `Lamp`, then click `Crate` without pressing Enter: `Crate` is renamed too. The same happens with Position X.
- The change to the first object has no undo step.

| Cause | Where |
|---|---|
| The fields of every object have the same ImGui id (`##name`, the Transform rows). When the target changes, ImGui hands the text of the field that just lost focus to the field with the same id, which now belongs to another object | `ObjectInspector::DrawHeader`, `ComponentInspector::Draw` |
| `InspectorEdit::NeedsSnapshot` replaces the state from before the edit as soon as the target changes, and leaves the edit marked as in progress | `InspectorEdit.cpp` |
| Assets have the same two problems: `ReflectedAssetInspector` keeps one "editing" flag and saves whichever asset is shown when the field is released | `ReflectedAssetInspector.cpp` |

## 3. Design

- `InspectorPanel` pushes an ImGui id for its target (object, asset, collection or Level) around everything it draws. No text can move between targets.
- ImGui applies a typed number only when its field is left. The Inspector therefore draws the old target for one more frame after the selection changes, so the value reaches the object it was typed for.
- When the target changes, or the window is not drawn, `InspectorPanel::FinishEdits` ends the edit in progress before anything else is drawn. Each inspector has `FinishEdit()`:
  - `ObjectInspector` records the undo step of the object that was edited.
  - `LevelInspector` records the undo step of the Level's settings.
  - `AssetInspector` saves the asset that was edited.
- `InspectorEdit` remembers the ImGui item that started the edit. The edit ends when that item is released or another item becomes active, so clicking **Open** or **Apply All** also ends it first.
- `InspectorEdit::TakeUnfinished` returns the target of an unfinished edit and clears it.

Side effect: whether the Transform section is collapsed is now remembered per object, as it already was for every other component.

## 4. Tests

- `InspectorEditTests`: an edit left for another target is handed back once with its first state; activating another item ends an edit; a drag is still one edit.
- In the editor: type a name and a position, click another object, check both objects and undo.
