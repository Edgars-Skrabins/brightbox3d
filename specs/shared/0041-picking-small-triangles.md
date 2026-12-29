# Spec 0041: Small triangles can be picked

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

Clicking a model selects it whatever the size of its triangles.

## 2. Current state

`Ray::IntersectsTriangle` ignores a triangle when the determinant is below `1e-6`. The determinant grows with the area, so triangles of about a millimetre are treated as parallel to the ray. Models made in kilometres or with fine detail cannot be clicked.

## 3. Design

The determinant is compared with the lengths of the edges and the direction, so the limit is an angle and not a size. A triangle without an area is still ignored.

## 4. Tests

`MathTests`: triangles from ten kilometres down to a hundredth of a millimetre are hit; parallel and empty ones are not.
