# Spec 0052: Flat objects keep their rotation

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

An object with a scale of 0 on an axis keeps its rotation when it gets another parent.

## 2. Current state

`Matrix4::Decompose` returns no rotation as soon as one scale is 0.

## 3. Design

The missing axes are rebuilt from the others. With two flat axes only the direction of the remaining axis is known, and it is kept. A matrix without any axis gives no rotation.

## 4. Tests

`MathTests`: a matrix with one flat axis keeps its rotation, and with two flat axes the direction of the remaining one.
