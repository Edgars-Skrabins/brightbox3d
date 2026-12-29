# Spec 0051: Fonts follow their assets

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

A font that is added, changed or removed while the editor is open is used at once.

## 2. Current state

`FontLibrary` keeps the first result for a family for good, also when the font was missing.

## 3. Design

Each entry remembers its asset and content version. When the revision of the `AssetDatabase` changes, entries that no longer match are dropped and loaded again on their next use. `FontLibrary::Clear` was never used and is gone.

## 4. Tests

`UITests`: a font that appears is used, stays the same while unchanged, and falls back to the default when removed.
