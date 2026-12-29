# Spec 0036: Assets that appear are announced

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

A texture, model or Variant that is missing and then appears in the project shows up without reopening it.

## 2. Current state

`AssetDatabase::Refresh` broadcasts `OnAssetChanged` only for assets it knew before. `GpuResourceCache` remembers a missing texture or model as empty until it hears about it. An asset restored from version control or the Trash, or pulled in by another developer, is new to the database, so everything using it stays empty. Placed instances of a restored Variant stay placeholders.

## 3. Design

- `RegisterScanned` reports new assets as changed too. `Refresh` broadcasts `OnAssetChanged` for them.
- The first scan of `Open` announces nothing: nothing can have been cached from a project that was not open. `Open` scans through a private function that `Refresh` also uses, and only `OnRefreshed` is broadcast.

## 4. Tests

- `AssetDatabaseTests`: a new and a restored asset are announced once; opening a project announces nothing.
- `RendererTests`: a texture that was missing is loaded by `GpuResourceCache` after it appears.
