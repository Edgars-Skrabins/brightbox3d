# Spec 0024: Several copies of a game at once

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

A packaged game can run more than once at the same time, and never starts without its game code.

## 2. Current state

`GameModule::LoadCopy` loads a copy of the game module so the original can be compiled again. The player puts it in a folder shared by all running copies, always as `<module>_1`. Windows does not allow replacing a loaded library, so the second copy of the game logs `cannot copy module` and runs with no gameplay. On macOS the file is overwritten while the first game uses it. Two editors with the same project open have the same conflict in `Cache/HotReload`.

## 3. Design

- Copies are named `<module>_<process id>_<generation>`. Two running programs never use the same file.
- `GameModule::Load` first deletes the copies of programs that are no longer running, so crashes do not leave files behind forever. A copy whose process is running is never touched.
- `Core::Process` gets `CurrentId()` and `IsRunning(id)`. A process that exists but may not be inspected counts as running.
- The player stops when its game code cannot be loaded. It logs the reason and shows it in a message, like a lost graphics device; runs with `--frames` show no message. A packaged game whose manifest names a module that is missing also stops. A project that has no compiled scripts still runs.

## 4. Tests

- `GameModuleTests`: copies of finished processes are deleted, those of running ones are kept.
- `CoreTests`: `IsRunning` for this process and for an id that no process has.
- By hand: start a built sample twice and check that both load their module; remove the module and check that the game refuses to start.
