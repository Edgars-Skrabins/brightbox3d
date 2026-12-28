# Spec 0033: Crashes in game code are handled fully on macOS

Status: **in progress** (requested 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

A crash in game code is contained every time on macOS, with the right name and the source line, as on Windows.

## 2. Current state

- The signal handler leaves with `siglongjmp` from the alternate signal stack. Repeated stack overflows end the program with an illegal instruction signal, which macOS sends when it cannot deliver another signal.
- A stack overflow is reported as an invalid memory access.
- An exception leaving a `noexcept` function and a pure virtual call are reported as an abort.
- `SymbolLookupApple` returns function names only, so errors have no file and line.

## 3. Design

- The handler stores the fault, changes the interrupted context to continue in `ReturnToGuard` on the guard's own stack, and returns. macOS then leaves the signal stack in the normal way, and `ReturnToGuard` jumps to the guard.
- An invalid access inside the thread's stack or the 1 MB below it is a stack overflow.
- `FaultGuardApple` installs a terminate handler and defines `__cxa_pure_virtual`. Both raise their own `FaultKind`.
- `SymbolLookupApple` asks `atos` for files and lines when the developer tools are installed. Game code can only be compiled with them. `xcode-select -p` is asked first, because `atos` opens an installer without them.
- Frames of the engine library keep only their function name, because reading its debug data takes seconds and errors only point to game code.
- `GameErrors` looks up source lines only when a source root is set, so shipped games never start `atos`.
- When the macOS tests fail, CI runs the crash tests again in the debugger and prints where they ended.
- Apple processors do not fault when an integer is divided by zero, so there is nothing to contain.

## 4. Tests

- `FaultGuardTests` on macOS: every kind three times in a row. Division by zero is skipped on ARM.
- `GameErrorTests` and `GameIsolationTests`: the source line is reported on macOS too.
