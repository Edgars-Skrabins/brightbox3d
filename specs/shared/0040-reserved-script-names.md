# Spec 0040: Reserved words are not script names

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

The editor does not create a script that can never compile because of its name.

## 2. Current state

`ScriptFiles::IsClassName` accepts C++ keywords such as `class` or `int`. The script is created or renamed, and the whole project stops compiling.

## 3. Design

`IsClassName` refuses the C++20 keywords and alternative operator names. Creating and renaming a script both use it and show the existing message.

## 4. Tests

`ScriptLibraryTests`: keywords are refused; names that only contain one, such as `classic` or `Int`, are accepted.
