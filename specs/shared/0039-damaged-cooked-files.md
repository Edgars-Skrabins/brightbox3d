# Spec 0039: Damaged cooked files fail to load cleanly

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

A damaged cooked file is refused by its importer. It never ends the program.

## 2. Current state

- `BinaryReader` checks `offset + length > size`. A huge stored length overflows the sum and passes, and the read throws or leaves the buffer.
- `ModelAsset` and `TextureAsset` resize their lists to a stored count without checking it.

## 3. Design

- Every check compares with `Remaining()`, and `ReadVector` divides instead of multiplying.
- `BinaryReader::ReadList` reads a count and then one element at a time. It refuses a count larger than the remaining bytes and stops at the first failed element, so memory use follows the data that is really there. `ModelAsset` and `TextureAsset` use it.

## 4. Tests

`BinaryStreamTests`: huge lengths for strings, vectors and lists. `RenderingAssetTests`: models and textures with a huge count and cut off at every length are refused.
