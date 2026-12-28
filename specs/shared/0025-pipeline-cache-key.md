# Spec 0025: Pipelines are cached by their full state

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

What was drawn earlier never changes how something is drawn now.

## 2. Current state

`ShaderLibrary` caches pipelines by `PipelineKey`: program, first color format, cull mode and depth test. Everything else in `RHI::PipelineDesc` is ignored, so the first pipeline created for a key is used for every later request.

The directional and the local shadow pass use the same key with different states:

| Pass | Depth clip | Slope bias |
|---|---|---|
| `ShadowPass` | Off | `ShadowSlopeBias` |
| `LocalShadowPass` | On | `LocalShadowSlopeBias` |

When a Level with only spot or point lights is drawn first, the directional shadow map is drawn with depth clip on. Casters in front of the cascade are cut off and their shadow is missing (6154 of 57600 pixels differ in the test scene). In the other order the local shadows get the wrong bias.

## 3. Design

- `PipelineKey` is made from the program and the whole `PipelineDesc`: topology, rasterizer, depth and stencil, blend states, color formats and depth format. The vertex layout and the shaders follow from the program.
- `ShaderLibrary::GetPipeline(program, desc)` builds the key itself. Callers can no longer leave a field out.
- The RHI state structs get a defaulted `operator==`. The hash covers every field.

## 4. Tests

- `ShaderProgramTests`: keys and hashes differ for every field.
- `RendererTests`: a sunny scene looks the same whether or not a spot light scene was drawn before it.
