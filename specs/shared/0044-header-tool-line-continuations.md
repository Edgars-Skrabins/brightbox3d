# Spec 0044: Continued macros with Windows line endings

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

`BrightHeaderTool` reads a header the same way whatever its line endings.

## 2. Current state

A macro is skipped to the end of its line, following `\` at the end of a line. Only `\` followed by a line feed counts, so in a file with CRLF the second line of a macro is read as code.

## 3. Design

The tokenizer accepts both line endings after the `\`.

## 4. Tests

`HeaderToolTests`: a continued macro is skipped with both line endings.
