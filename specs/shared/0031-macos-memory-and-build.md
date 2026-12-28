# Spec 0031: Temporary macOS objects are released every frame

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

The editor and the player do not collect temporary Metal objects while they run, and CI builds on macOS without starting more compilers than the machine has cores.

## 2. Current state

Command buffers, encoders, drawables and descriptors are autoreleased. No code opens an autorelease pool, so they are not reliably freed while the main loop runs.

The CI job builds with an unlimited `cmake --build build -j` and was stopped after 90 minutes.

## 3. Design

- `Platform::AutoreleasePool` opens a pool in its constructor and drains it in its destructor. It does nothing on Windows. A class is used because a frame goes from `BeginFrame` to `EndFrame` through C++ code that cannot contain an `@autoreleasepool` block.
- `EditorApplication::Run` and `PlayerApplication::Run` create one at the start of every loop iteration.
- `MetalDevice` wraps `CreateShader`, `CreatePipeline`, `ReadTexture` and `UploadThroughStaging` in `@autoreleasepool`, because they also run before the main loop starts.
- `ci.yml` passes the number of cores to `-j`.

## 4. Tests

`AutoreleasePoolTests` (macOS only): an autoreleased object is freed when the scope ends.
