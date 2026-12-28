# Spec 0028: Assets are found by path after swaps

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

`AssetDatabase::FindRecordByPath` finds every asset that is in the project, whatever was renamed since the last refresh.

## 2. Current state

`m_pathIndex` maps paths to GUIDs. `RegisterRecord` removes the old path of a moved asset, and `RemoveMissing` removes the path of a deleted one, without checking whom the entry belongs to by then. When another asset has taken that path in the same refresh, its new entry is removed:

- `A` and `B` swap names: one of the two is not found.
- `B` is deleted and `A` renamed to `B`: `B` is not found.

References by path (`ResolveReference`, used by UI files) then fail until the project is opened again.

## 3. Design

`AssetDatabase::ForgetPath(record)` removes an entry only when it still points to that record's GUID. Both places use it.

## 4. Tests

`AssetDatabaseTests`: both cases above.
