# Spec 0026: Mirrored objects are drawn right side out

Status: **done** (requested 2026-12-28, implemented 2026-12-28)
Written: 2026-12-28
Last updated: 2026-12-28

## 1. Goal

An object with a negative scale on one or three axes looks like a mirrored object, not like one turned inside out.

## 2. Current state

Mirroring reverses the winding of every triangle. `GBufferPass` and `TransparentPass` always cull back faces with clockwise triangles as the front, so the near side of a mirrored object is removed and the inside of its far side is drawn with flipped normals. Double-sided materials are drawn completely, but with inverted normals. The bitangent of normal maps is inverted as well, because the shader keeps the sign stored in the mesh.

## 3. Design

- `Math::Matrix4::IsMirrored()` is true when the determinant of the upper 3 × 3 part is negative.
- `RenderPass::GetMeshPipelines` returns four pipelines, single and double sided, each normal and mirrored. The mirrored ones set `RasterizerState::frontCounterClockwise`, which both backends already support. Culling and `SV_IsFrontFace` are then right without changing the pixel shaders.
- `DrawItems` picks the pipeline per item. The shadow passes cull nothing and use one pipeline for all items.
- `ObjectConstants::params.y` holds 1, or -1 for a mirrored object. `MeshVS` multiplies the tangent's sign by it.

## 4. Tests

- `MathTests`: `IsMirrored` for one, two and three negative axes and for rotations.
- `RendererTests`: a mirrored scene is the exact reflection of the original, with single-sided, double-sided, transparent and normal-mapped materials.
- The Metal path uses the same RHI state and shader source; it is compiled by CI but was not looked at.
