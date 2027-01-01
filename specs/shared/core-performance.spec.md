# Core performance — Spec

**Type:** feature
**Status:** approved
**Last updated:** 2027-01-01

# Part 1 — Business logic and usage

The engine should stay small for a small game and hold up in a big one. Measured on 2027-01-01 (Apple M3 Pro, 12 cores, 1280 × 720, RelWithDebInfo, CPU medians from a test program):

| Work per frame | 1,000 | 5,000 | 10,000 | 50,000 |
|---|---|---|---|---|
| Drawing meshes, no shadows | 0.72 ms | 3.31 ms | 7.19 ms | |
| Drawing meshes, shadow light, nothing moves | 0.85 ms | 3.93 ms | 8.40 ms | |
| Drawing meshes, shadow light, all move | 1.30 ms | 6.18 ms | 11.62 ms | |
| Updating objects that do nothing | 0.03 ms | | 0.36 ms | 5.47 ms |
| Physics, 500 and 2,000 bodies | 0.35 ms | 1.28 ms | | |

Drawing many meshes is by far the most expensive, since every mesh is its own draw call with its own constants and textures. This spec lowers these costs in the order of their size. Every step is measured with the benchmarks of `profiler.spec.md` and stays only if it reaches its goal.

- **Users:** everyone who makes a game with the engine. Nothing has to be turned on, and no script changes.
- **Usage:** two new import settings, both on by default:
  - Model: **Generate LODs** makes simpler versions of a mesh for far away.
  - Texture: **Compress** stores a texture in a form the GPU reads directly. It is off by default in 2D projects, because it blurs pixel art.
- **Rules:**
  - Scripts see no difference. Callbacks run in the same order, on the main thread, with the same errors.
  - Pictures stay the same, except for what LODs and compression change by nature, and that must not be visible at normal size.
  - Existing projects get the new versions of their assets by importing them again on first open. Their files don't change, so there is no migration.
- **Steps and goals** (CPU and GPU times are medians of the benchmark named, compared with the run right before the step):

| Step | Benchmark | Stays if |
|---|---|---|
| B. Instancing | `MovingMeshes` | CPU frame at most half |
| C. Update lists | `IdleObjects` | `Level.Update` at most a fifth |
| D. Jobs | `MovingMeshes` | `Renderer.Collect` at most half |
| D. Jobs | importing 32 textures | at most a third of the time |
| E. LODs | `DetailedMeshes` (new) | GPU frame at most half |
| F. Compression | `Textures` (new) | GPU memory at most a third |

  No step may make another benchmark's time worse by more than 5%. A step that misses its goal is taken out again, and its numbers are written down here.
- **Out of scope:**
  - Running scripts on several threads. It would break every script that touches another object.
  - Skipping hidden objects (occlusion culling) and letting the GPU pick what to draw. They only pay off in scenes bigger than the benchmarks.
  - Physics. 2,000 bodies take 1.3 ms and Jolt already uses all cores.
  - LODs made by hand, and better but slower texture formats such as BC7.
  - Loading textures bit by bit (streaming).

# Part 2 — Technical details

## 2.1 Tools and libraries

- **meshoptimizer** v1.3 (new, MIT license, FetchContent) simplifies meshes. Writing a good simplifier is a project of its own.
- **stb_dxt** v1.12 is part of the `stb` the engine already fetches. It compresses a 2048 × 2048 texture to BC1 in about 45 ms on one core (measured). Macs with Apple chips read BC formats (checked on an M3 Pro), and so does every DX11 GPU.

## 2.2 Structure

### B. Instancing

Today `RenderPass::DrawItems` sets a pipeline, two constant blocks and five textures with samplers for every item, and `DrawCollector::CollectDraws` looks up the model and resolves the material again for every item in every frame.

- **Materials are resolved once per frame.** `DrawCollector` keeps a list of `MaterialBinding`s per frame and finds them by material asset, or by model path and slot for embedded materials. `DrawItem` holds an index into it. The model is only loaded when a slot needs its embedded material.
- **Draw batches.** New `Rendering/DrawBatches.h/.cpp` groups items with the same mesh, sub-mesh, LOD, material and mirroring into one instanced draw. Opaque groups are ordered by their nearest item, and the items in them from near to far. Transparent items keep their exact order from far to near, and only neighbours are grouped.
- **Instance data.** `MeshInstance` holds the world and previous world matrix as three rows each: 96 bytes. All instances of a pass go through one `SetVertexData` into vertex slot 1, and each batch uses `firstInstance`. `RHI::VertexSemantic` gets `Instance`, used with indices 0 to 5.
- **Shader.** `Surface.hlsl` reads the instance instead of `ObjectConstants`, which is removed from the shader together with its C++ struct. The slot number stays, because the sprite pass uses it for its own constants. The normal is transformed with the cofactors of the world matrix, which replaces an inverse matrix per object on the CPU. The mirroring sign in `ObjectParams` comes from the same matrix. The object id that `GBufferPS` writes is read by nothing, so it is removed from the shader, `DrawItem` and the G-buffer.
- All mesh passes use this path (`GBufferPass`, `ShadowPass`, `LocalShadowPass`, `TransparentPass`), and so do the editor's thumbnails, which use the same renderer. There is no second path for single objects.

### C. Update lists

Today `Level::DispatchUpdate` calls three update callbacks on every object and component, though most don't override any, and `RunPendingStarts` visits all of them too.

- **Which types update.** `TypeInfo` gets `UsesCallback(GameCallback)` for the three updates. The code `DeimosHeaderTool` generates fills it by comparing the type of `&T::OnGameUpdate` with the one declared in `EngineObject`. If the function can't be named from there, for example because it is protected or overloaded, the type counts as using it. Checked with a small program: inherited, protected and overloaded cases all come out right or on the safe side.
- **Lists.** New `Level/UpdateLists.h/.cpp` holds one list per callback, in today's order: objects with their components, then engine objects, then subsystems. It is built again before a callback runs if objects or components were added, removed, moved or replaced. `IsUpdatable` is still asked right before each call, so turning something off works at once.
- **Starts.** Objects that wait for `OnGameStart` are noted when they are added or enabled, and `RunPendingStarts` only looks at them, in today's order.
- **Components by type.** `Level::FindComponentsOfType` keeps its results until the structure changes, for the renderer, which asks for the same types every frame. Previous world matrices are then a list in the same order, instead of two hash maps per view.

### D. Jobs

New `Core/Jobs.h/.cpp` with a single function:

```cpp
namespace DeimosForge::Core::Jobs
{
    void ParallelFor(size_t count, size_t batchSize, const std::function<void(size_t begin, size_t end)>& work);
}
```

It starts one thread per core, minus one, on first use. The calling thread works too, and the call returns when everything is done. A call from inside a job runs right there. The first exception is thrown again in the caller. Only engine code runs in it, never game code.

- **Collecting draws** becomes two parts. On the main thread: look up meshes and materials and bring world matrices up to date, because transforms and caches are not made for several threads. In parallel: bounds, visibility, distance, LOD and instance data, each item into its own place, so the result doesn't depend on timing.
- **Importing:** mip levels, texture compression and the meshes of a model.
- Worker threads have a name in the profiler.

### E. LODs

`ModelImportSettings` gets `generateLods` (on). `ModelImporter` makes up to three simpler levels per sub-mesh with `meshopt_simplifyWithAttributes`, each with about a third of the triangles of the one before, keeping normals and UVs in mind. It stops when a level has fewer than 128 triangles or saves less than 20%. Levels are extra index ranges over the same vertices, so `MeshData` and `GpuMesh` get a list of `MeshLod { subMeshes, error }`, and level 0 is the original.

For each object, the collector takes the simplest level whose error is smaller than one pixel on screen. The nearest view point of its bounds decides, and orthographic views use their size instead of the distance. To keep a level from flickering at the border, an object goes back to a finer one only when the error is above one pixel, and to a simpler one when it is below 0.8. Shadows use the level of the main view, so objects don't shade themselves wrongly. Physics, picking and the editor's tools always use level 0.

### F. Texture compression

`TextureImportSettings` gets `compress` (on, and off in `TextureProfile::PixelArt`).

| Texture | Format | Size compared with RGBA8 |
|---|---|---|
| Normal map | BC5 | a quarter |
| With transparency | BC3 | a quarter |
| Everything else | BC1 | an eighth |
| HDR, or width or height not divisible by 4 | as today | |

- New `Rendering/BlockCompression.h/.cpp` compresses and expands single mip levels with `stb_dxt` and a small decoder. The decoder is needed by what reads pixels on the CPU: `TexturePreviews`, `Thumbnails` and `SpritePicking`.
- `TexturePixelFormat` and `RHI::Format` get `BC1`, `BC3` (each also sRGB) and `BC5`. `FormatBytesPerPixel` is joined by `FormatRowPitch(format, width)` and `FormatRowCount(format, height)`, which `UpdateTexture` uses in both backends. The mip levels are made before compressing.
- `Surface.hlsl` works out the third part of a normal from the other two for every normal map, compressed or not, so there is one way to read them.

**Known limit:** textures shown in game UI are compressed like all others in a 3D project, and smooth gradients in UI art can show blocks. The remedy is to turn off Compress for that texture. There is no automatic exception, since an image doesn't say where it is used.

Both importers get a new version number, which makes every project import its models and textures again.

## 2.3 Decisions

1. **What comes first?** Instancing, because the measurements say so. Jobs come after it: spreading thousands of needless draw calls over cores would hide the cost, not remove it.
2. **What happens to a step that misses its goal?** It is taken out. Code that isn't faster is only more code.
3. **Where does instance data live?** In a vertex stream filled every frame. Both backends already support it and give it fast temporary memory. A GPU buffer that only holds changes would save little at these sizes.
4. **One shader for single and many objects?** Yes. An instance count of one costs the same as today, and two paths must be kept the same forever.
5. **How does the engine know who overrides an update?** The compiler tells the generated code. Rejected: a tag in `DeimosClass` that people and agents would forget.
6. **Why does the list keep today's order instead of grouping by type?** Grouping could be a bit faster, but scripts may rely on the order.
7. **Why only `ParallelFor` and no job handles or priorities?** Nothing in this spec needs more.
8. **Should Jolt and Level streaming use the same threads?** No. Jolt works while the main thread waits for it, so the two sets of threads don't compete, and it has nothing to gain at 1.3 ms. Level loading takes long and would block the frame's work.
9. **LODs by distance or by error?** By error on screen. It needs no numbers per object and adapts to size, screen and field of view.
10. **Why is there no LOD component?** Nobody would need to set it. Turning it off per model is enough.
11. **BC7 instead of BC1 and BC3?** It looks better, but needs another library and is much slower to make. It can be added as a format later.
12. **Compress on import or when packaging?** On import. The editor then shows what the game will show, and there is one cooked format.

**Depends on:** `profiler.spec.md` (benchmarks, budgets and markers) and `packages.spec.md` (the renderer without 2D), both merged first, and through them on `agent-loop.spec.md`. Build it last and alone: it changes the renderer, the Level's update and both importers. `core-gaps.spec.md` should be merged before it, because both change `Level::Tick`.

# Part 3 — Implementation TODO

Read Part 1 and Part 2 before starting. Work through the tasks in order and tick each one when it is done. Every block ends with a measurement: run the benchmarks before and after on the same quiet machine, write both numbers into the table in A3, and keep or remove the step by the rules in Part 1.

Baseline before starting: run `./build/bin/DeimosTests` and the benchmarks, and write the counts here.

### A. Measuring
- [ ] A1. Add the benchmark Levels `DetailedMeshes` (300 spheres of about 100,000 triangles, from near to far) and `Textures` (32 materials with 2048 × 2048 color, normal and roughness maps). `BenchmarkTests` writes their models and images into its copy of the project, so the repository stays small.
- [ ] A2. Add a picture test, `Tests/Rendering/ReferenceImageTests.cpp`: it draws a fixed scene with opaque, masked, transparent, mirrored, unevenly scaled and shadow-casting meshes, and compares it with `Tests/Rendering/Reference/Meshes.png`, with a small tolerance per pixel. Make that image with the code before this spec, on the reference machine of `Budgets.json`, and commit it together with the machine's device name and the build type. GPUs differ slightly, so the test follows the rule of the time budgets: it compares only on the machine the image was made on, and otherwise skips with a message. A change that is meant to alter the picture makes a new image, with the reason in the commit.
- [ ] A3. Write a table with all benchmarks, their numbers before, and a column per block into this spec.

### B. Instancing
- [ ] B1. Resolve materials once per frame. Tests in `DrawCollectorTests`: two objects with the same material share one binding; a changed material shows in the next frame; embedded materials of two models are not mixed up.
- [ ] B2. Add `DrawBatches`. Tests in `Tests/Rendering/DrawBatchTests.cpp`: same items become one batch; a different mesh, sub-mesh, material or mirroring splits it; transparent order is kept exactly.
- [ ] B3. Add `VertexSemantic::Instance` to both backends, change `Surface.hlsl` and the mesh passes, and remove `ObjectConstants`. The reference image is unchanged. `RHITests` get an instanced draw with `firstInstance` above 0.
- [ ] B4. Check everything that draws meshes: thumbnails and every debug view. Compare editor screenshots before and after.
- [ ] B5. `RenderStatistics` counts draw calls and instances. Update the status bar and the profile report. Measure.

### C. Update lists
- [ ] C1. Add `UsesCallback` to `TypeInfo` and the generated code. Tests in `Tests/Reflection/`: not overridden, overridden, inherited from a base that overrides, protected, overloaded, and a class from a game module.
- [ ] C2. Add `UpdateLists`. First write tests that record the order of all callbacks in a Level with parents, components, engine objects and subsystems, and run them on the old code. They must pass unchanged on the new one. Include: adding, destroying, turning on and off, and moving objects from inside an update, for objects before and after the one running.
- [ ] C3. Note pending starts. The same order tests cover starts, including an object enabled later.
- [ ] C4. Keep the results of `FindComponentsOfType` and replace the previous world maps. Test that added, removed and hot reloaded components are seen in the same frame as before, and that motion vectors of a moving object are right after another one is removed.
- [ ] C5. Run the hot reload and isolation tests again with more than one reload. Measure.

### D. Jobs
- [ ] D1. Add `Core/Jobs.h/.cpp`. Tests in `Tests/Core/JobTests.cpp`: every index exactly once, for 0, 1 and many; nested calls; an exception reaches the caller and the next call works; several thousand small calls.
- [ ] D2. Split `CollectDraws` into its two parts. Test that the items are the same as with one thread. Run the rendering tests once with `-fsanitize=thread` and write the result here.
- [ ] D3. Use it for mips and for the meshes of a model. Measure drawing now, and importing after F.

### E. LODs
- [ ] E1. Add meshoptimizer to `Dependencies.cmake`, with its license in `ThirdPartyLicenses.cmake`.
- [ ] E2. Make LODs in `ModelImporter`, store them in the cooked file (read with `ReadList`) and raise the version. Tests: a dense sphere gets three levels with fewer triangles each; a cube gets none; the setting turns them off; borders between sub-meshes have no holes; a damaged file is an error.
- [ ] E3. Choose the level in the collector. Tests: near, far, orthographic, no flicker at the border, shadows with the same level.
- [ ] E4. Show the levels and their triangles in the model's Inspector. Compare screenshots of ArenaDemo with and without LODs. Measure.

### F. Texture compression
- [ ] F1. Add the formats and pitch functions to the RHI and both backends. Tests: upload and sample each format with mips down to 1 × 1.
- [ ] F2. Add `BlockCompression` with tests: a compressed and expanded gradient stays within a small error; transparency and both parts of a normal survive.
- [ ] F3. Use it in `TextureImporter` and raise the version. Tests for each row of the table in 2.2, and that 2D projects stay uncompressed.
- [ ] F4. Change reading normals in `Surface.hlsl`. Update the three CPU readers and test picking a sprite by its transparency with a compressed texture.
- [ ] F5. Compare screenshots of both samples, and of a UI image with a smooth gradient with Compress on and off. Mention the limit and its remedy in `README.md`. Measure memory and the import time of 32 textures, which also decides D3.

### G. Documentation
- [ ] G1. Update `CLAUDE.md`: how to add data per object or per material, that game code never runs in a job, the new shared utilities and library. Update the tech stack in `README.md`.
- [ ] G2. Set the budgets in `Budgets.json` to the new numbers. Package sizes may grow only by what the new code needs; write down how much.

### Z. Wrap-up
- [ ] Z1. Build, run `./build/bin/DeimosTests` and all benchmarks. The table in A3 is complete, with what was kept and what was removed.
- [ ] Z2. Manual check: play both samples in the editor and packaged, look at each debug view, and fly away from and toward detailed meshes.
- [ ] Z3. Say in the pull request that Windows was not built, and that instancing, the BC formats and the changed shader are untested on DX11.
