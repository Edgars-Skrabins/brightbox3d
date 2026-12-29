# Spec 0047: Pixel properties refuse other units

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

A CSS value that is not supported is reported and never misread.

## 2. Current state

Properties that only take pixels, such as `font-size` or `border`, drop the unit. `font-size: 50%` becomes 50 pixels and `auto` becomes 0.

## 3. Design

These properties accept only pixels. Any other unit is an invalid value and gives the usual warning.

## 4. Tests

`CssTests`: `%` and `auto` are refused, pixels still work.
