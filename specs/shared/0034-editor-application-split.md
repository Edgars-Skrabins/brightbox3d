# Spec 0034: EditorApplication is split by responsibility

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

`EditorApplication` starts the editor, runs its frames in order and shuts it down. Every other job has its own file. Nothing changes for the user, except the fix in §4.

## 2. Current state

`EditorApplication.cpp` has 973 lines and `EditorApplication.h` has 38 data members. Together they do these jobs:

| Job | Members |
|---|---|
| Panels: create, find, save, load, reset | `m_panels`, `m_activePanels` |
| Menu bar, toolbar, dock space, status bar | `m_resetLayout`, part of `m_options` |
| ImGui context, theme, fonts, backends | `m_iniPath`, `m_themeRevision`, `m_imguiPlatform`, `m_imguiRenderer` |
| Open and close projects, launcher, recent projects, upgrades, file changes | `m_recentProjects`, `m_launcher`, `m_projectUpgradeDialog`, `m_fileChanges` |
| Start and stop PlayMode | `m_requestPlay`, `m_requestStop` |
| Command line actions | `m_options`, `m_hasStartupActions` |
| Frame limit and screenshots | `m_exitAfterFrames`, `m_frameCount` |
| Window title, settings folder | `m_lastTitle` |

None of these can be tested without a window and a graphics device.

## 3. Design

New files in `Editor/Source`. Classes are owned by `EditorApplication`; namespaces hold no state.

| Unit | Kind | Responsibility |
|---|---|---|
| `PanelHost` | class | Owns the open panels and the active panel of each type. Creates, finds, draws, saves, loads and resets them |
| `MainMenu` | namespace | Draws the menu bar |
| `MainToolbar` | namespace | Draws the play buttons and the compile state |
| `EditorDockSpace` | class | Places the toolbar, dock space and status bar, applies the default layout, and docks the panel asked for with `--add-panel` |
| `EditorGui` | class | Owns the ImGui context and its backends, applies the theme when the preferences change |
| `ProjectSession` | class | Opens and closes projects; owns the launcher, the recent projects, the upgrade dialog and the file watcher |
| `PlayModeController` | class | Carries out play and stop requests between frames and ticks the running game |
| `StartupActions` | class | Applies the command line: creates or opens the project, selects, builds, plays |
| `FrameCapture` | class | Counts frames for `--frames` and saves the screenshots of the last one |
| `EditorTitle` | namespace | Makes the text of the window title |
| `UserSettings` | namespace | Finds and creates the user's settings folder |

Rules:

- The public functions of `EditorApplication` used by panels and commands keep their names and forward to the owner. Panels are still looked up through `EditorApplication`.
- `PlayModeController` uses `PlaySession`, not `EditorPlaySession`. `WantsStop` becomes a virtual function of `PlaySession` that returns `false`.
- `EditorApplication::Close` ends the editor after the current frame and `ReportFailure` makes its exit code non-zero. They replace writing `m_running` and `m_exitCode` in several places.
- The order of a frame, of the start and of the shutdown stays the same.

## 4. Fix included

Opening another project clears the texture previews; closing one does not, so previews of the closed project stay in memory. Both now use `ProjectSession::Close`.

## 5. Tests

- `PanelHostTests`: instance numbers are reused, the active panel is preferred and falls back to an open one, closed panels are removed, panels survive saving and loading, a missing file opens the default panels, a reset closes extra panels and restores missing ones.
- `PlayModeControllerTests`: play, stop, stop winning over play in the same frame, and leaving an edited Variant first.
- `EditorTitleTests`: without a project, with a Level, with unsaved changes, in PlayMode.
- `FrameCaptureTests`: the last frame is reported once; without a limit it never is.
- Editor screenshots of `Samples/ArenaDemo` before and after are compared, with and without `--play`.
