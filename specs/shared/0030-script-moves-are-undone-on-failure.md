# Spec 0030: A failed script move leaves both files in place

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

Moving a script moves its header and its source, or neither.

## 2. Current state

`ScriptFiles::MoveScript` moves the header, then the source. When the source cannot be moved, because the target folder has a file with that name or another program has it open, the header stays in the new folder and the script is split.

## 3. Design

`MoveScript` remembers the finished moves. When a later one fails, it moves the earlier files back and returns the error of the failed move.

## 4. Tests

`ScriptLibraryTests`: a move to a folder that already has the source file, and on Windows a move while the source is open. Both files stay where they were.
