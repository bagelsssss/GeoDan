# Owner decisions

Newest first. The full roadmap rewrite is coming from the owner; until then this file is the
authority where it disagrees with `ROADMAP.md`, `HANDOFF.md` or the design docs.

## 2026-12-03: analyzer restarts from scratch

- Physics rate for frame windows is **240 Hz** (fixed, not read from a recording).
- Previous session data is ignored for now. The analyzing part is rebuilt from scratch.
- The `alpha-branch` of the new repository was deleted by the owner.

## 2026-12-03: no preset difficulty anchors

Level difficulty is **no longer calibrated from preset anchor levels** such as Stereo Madness,
Jumper or Deadlocked. The Dan estimate must not be pulled toward a fixed value for any named level.

What this changes in the docs and code, until the owner writes the new method:

- "Deadlocked comes out at 6.50", "re-record the anchors" and "fit the anchor curve" are withdrawn.
- `core/dan_mapping.hpp` (the 22 Robtop anchors and the anchor curve), `deadlockedCalibrationAnchor()` in
  `core/dan_analyzer_model.hpp` and the anchor mode of `dan_cli` are **legacy**. They stay in the tree and
  keep their tests, but nothing new should depend on them and their outputs are not meaningful Dan values.
- The new calibration method is not decided yet.

## 2026-12-03: repository and mod id

- The old repository is now `bagelsssss/GeoDan-alpha` (kept as the history). `bagelsssss/GeoDan` is the new
  repository and starts from one commit.
- Everything is Claude's work from here on; the Codex workflows and coordination files were removed.
- The mod id is `bagelsssss.geodan` (was `local.geodan-tools`). Settings and recordings live in
  `geode/mods/bagelsssss.geodan/`, so the old `local.geodan-tools` folder is no longer read.

## 2026-12-03: hub layout

The Tools button is a debug option outside the hub window, at its bottom-left.
