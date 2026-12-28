# Spec 0027: Instances of a missing Variant keep edits

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

Renaming, moving, disabling or adding children to an instance whose Variant is missing survives saving, and is still there when the Variant returns.

## 2. Current state

An instance whose asset cannot be loaded becomes a placeholder object that holds the saved JSON. `LevelWriter::WriteNode` writes that JSON back with only the id updated. Every edit made to the placeholder is dropped without a message. An instance that was disabled is also shown as active.

## 3. Design

| Part | Saved |
|---|---|
| Name, active, transform | Written from the placeholder over the saved JSON |
| Overrides, and children attached to a part of the Variant | Kept as saved, since those parts are unknown while the Variant is missing |
| Children of the placeholder itself | Written to `children` without `attachTo` |
| Components | Cannot be added. The Inspector says why instead of showing **Add Component** |

Reading: children without `attachTo` become real objects under the placeholder, so they stay visible and editable after a reload. All other children stay in the saved JSON. When the Variant returns, `ReadForeignChildren` already attaches children without `attachTo` to the instance's root. The placeholder now also reads `active`.

A stored `attachTo` belongs to the place the instance was saved in, so it is dropped when the placeholder is written and set again only when it is still a child of an instance.

Undo snapshots use the same writer, so edits to a placeholder can now be undone too. The file format does not change.

## 4. Tests

- `VariantTests`: edits to a placeholder survive writing and reading; children attached to unknown parts are kept.
- `EditorTests`: delete a Variant's file, edit its instance, save, bring the file back, and check name, position, state, overrides and the added child.
