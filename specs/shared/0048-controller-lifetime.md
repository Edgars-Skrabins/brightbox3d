# Spec 0048: Widget controllers are destroyed only after they were created

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

`OnDestroyed` is called exactly for the controllers that received `OnCreated`.

## 2. Current state

A document creates its controllers while loading, and calls `OnCreated` with the first update. `OnDestroyed` is called for all of them, also when the document was never updated or failed to load.

## 3. Design

`Document` calls `OnDestroyed` only after `OnCreated`, and drops the controllers of a document that failed to load.

## 4. Tests

`UITests`: a failed document, one that was never updated, and one that was.
