# Spec 0042: Deleting from the Level Contents menu is safe

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

Deleting objects with the right-click menu never touches an object that no longer exists.

## 2. Current state

The menu is drawn inside the row it belongs to. `Delete` destroys the object, and the tree then goes on with the same row: it reads the children of the destroyed object, and the rows of other deleted objects still in its list. The memory is already freed, so the editor can crash.

## 3. Design

A right click only remembers the id of the object. `LevelContentsTree` draws the menu once, after all rows, and finds the object by its id. If the object is gone, the menu closes. `EditorApplication` creates its `PanelHost` in its constructor, so commands that look up panels also work before a window exists.

## 4. Tests

`LevelContentsTreeTests` click through the real menu with an object whose memory becomes unreadable once deleted: an object with a child, and two selected objects.
