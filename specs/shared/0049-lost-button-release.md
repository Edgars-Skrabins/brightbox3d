# Spec 0049: A press without a release is no click

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

Losing the focus of the window while a button is held never clicks it.

## 2. Current state

If the release of the mouse is not seen, the element stays pressed. The next press anywhere counts as its release, so a click can fire on its own.

## 3. Design

`DocumentInput` cancels the press when the mouse button is up without a release.

## 4. Tests

`UITests`: a press without a release leaves the button, and the next press fires nothing.
