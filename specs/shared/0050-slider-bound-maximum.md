# Spec 0050: Sliders follow a bound maximum

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

`max="{path}"` works on a `Slider` as it does on a `ProgressBar`.

## 2. Current state

The binding is read for progress bars only. A slider keeps its default maximum without a warning.

## 3. Design

`BindingUpdater` reads `max` for both, before the value.

## 4. Tests

`UITests`: a slider takes its maximum from the binding.
