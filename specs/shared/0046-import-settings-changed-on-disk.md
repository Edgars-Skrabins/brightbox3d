# Spec 0046: Import settings changed on disk

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

A `.meta` file changed outside the editor, for example by version control, is imported again.

## 2. Current state

`AssetDatabase::Refresh` compares only the asset file. New import settings are used after the next start of the editor.

## 3. Design

`AssetRecord` keeps a `FileStamp` (time and size) of the asset and of its `.meta` file. A change of either counts as a changed asset. Settings saved by the editor update the stamp, so they are not imported twice.

## 4. Tests

`RenderingAssetTests`: a texture gets the settings written to its `.meta` file after a refresh.
