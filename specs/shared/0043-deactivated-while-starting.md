# Spec 0043: Objects deactivated while they start stay inactive

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

An object or component that is switched off by its own start callbacks stays off.

## 2. Current state

`Level::ApplyEnabledState` decides whether to enable before it runs the load callbacks, and uses that answer afterwards. An object that deactivates itself while loading is still enabled and updated. `Level::ActivateForPlay` also goes on loading its components.

## 3. Design

The state is read again after every callback. `ActivateForPlay` stops loading components once the object is inactive.

## 4. Tests

`LevelTests`: objects that deactivate themselves while starting, and components disabled while loading.
