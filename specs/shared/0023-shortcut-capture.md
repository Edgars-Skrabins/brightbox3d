# Spec 0023: Shortcuts work after one was captured

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

Changing a shortcut in Preferences pauses the other shortcuts only while a key is being captured.

## 2. Current state

`PreferencesPanel::CaptureShortcut` calls `CommandRegistry::SetShortcutsSuspended(true)` and nothing ever calls it with `false`. After the first capture no shortcut works until the editor restarts. Closing the Preferences window or switching to the Colors tab also leaves a capture waiting, which then takes the first key pressed when the page is shown again.

## 3. Design

- `CommandRegistry::SuspendShortcuts()` replaces the setter. It pauses shortcuts until the end of the next frame, and `BeginFrame` counts down. The panel calls it in every frame of a capture, so nothing has to turn shortcuts on again.
- The pause covers the whole next frame because panels dispatch their shortcuts before Preferences is drawn. The captured key therefore never runs a command.
- A capture ends when the Shortcuts page is not drawn: window closed or collapsed, or another tab.

## 4. Tests

- `CommandTests`: shortcuts are paused in the current and the next frame, and work after that.
- In the editor: capture a shortcut, then use Ctrl+D.
