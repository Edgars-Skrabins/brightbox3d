# Spec 0045: Assets named after objects get valid file names

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

Any object, Level or collection name can become an asset.

## 2. Current state

The file name is the object name as it is. `Door/Left` ends up in another folder, `../Outside` outside the chosen one, `What?` cannot be written on Windows, and `.hidden` is ignored by the database.

## 3. Design

`FileSystem::ToValidFileName` replaces characters that are not allowed, a leading dot, and a dot or space at the end with `_`. `AssetDatabase::MakeUniquePath(folder, name, type)` uses it, and Variants, Templates and collections get their path from there. The object keeps its name. A name typed in the New Level dialog may still contain a folder.

## 4. Tests

`CoreTests` for the names, `EditorTests` for Variants and Templates made from objects.
