# Spec 0032: The portable engine contains CMake on macOS

Status: **in progress** (requested 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

A packaged engine built on macOS can compile scripts and build games on a computer without CMake.

## 2. Current state

The package copies `CMAKE_ROOT` with `install(DIRECTORY)`. Homebrew makes `share/cmake` a symbolic link, and the install copies the link instead of the files. The packaged CMake stops with "Could not find CMAKE_ROOT". The license of CMake is not found for the same reason.

## 3. Design

- `BRIGHT_CMAKE_ROOT` is the real folder, found from the real path of a CMake module inside it.
- The package copies the contents of that folder to `BuildTools/share/<name of CMAKE_ROOT>`, the name that the CMake program looks for.
- The license is also searched next to a Homebrew installation.

## 4. Tests

`PortableEngineTests` in CI on macOS.
