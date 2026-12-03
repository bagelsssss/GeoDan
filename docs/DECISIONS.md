# Owner decisions

Newest first. The full roadmap rewrite is coming from the owner; until then this file is the
authority where it disagrees with `ROADMAP.md`, `HANDOFF.md` or the design docs.

## 2026-12-03: the analyzer reads data, not video (purpose of two stages changed)

**For every agent: this changes what two pipeline stages are for.**

- **Level recorder:** was "record the level to `video.mp4`" as the analyzer's input. Now it records
  **data** (a 240 Hz physics-step log, level objects, predicted paths). The video recording is kept only for
  memory levels and for previewing by eye. It is not an analysis input. The simulator and macro bot belong
  to this stage.
- **I/I Analyzer:** was "reads through all the frames of the video". Now it reads the step log and level
  objects and measures frame windows, timings and endurance. The image parser and the video-based code are
  legacy until the replacement exists.
- Reason: a 60 fps video holds one image per four physics steps, so 2 to 3 frame windows cannot be
  measured from it. Plan: [`ANALYZER-PLAN.md`](./ANALYZER-PLAN.md).

## 2026-12-03: analyzer restarts from scratch

- Physics rate for frame windows is **240 Hz** (fixed, not read from a recording).
- Previous session data is ignored for now. The analyzing part is rebuilt from scratch.
- The `alpha-branch` of the new repository was deleted by the owner.

## 2026-12-03: no preset difficulty anchors

Level difficulty is **no longer calibrated from preset anchor levels** such as Stereo Madness,
Jumper or Deadlocked. The Dan estimate must not be pulled toward a fixed value for any named level.

What this changes in the docs and code, until the owner writes the new method:

- "Deadlocked comes out at 6.50", "re-record the anchors" and "fit the anchor curve" are withdrawn.
- **Removed (2026-12-03):** `core/dan_mapping.hpp` (22 Robtop anchors, anchor curve), `core/difficulty_model.hpp`
  (Deadlocked = 6.50), `core/case_scorer.hpp`, `core/dan_scorer.hpp`, `cli/dan_cli.cpp`, their four tests, and
  `CalibrationAnchor`, `calibrateRawScore` and `deadlockedCalibrationAnchor` in `core/dan_analyzer_model.hpp`.
  `core/skill_solver.hpp` stays as legacy until the new measures replace it. Doc passages that describe the
  anchor workflow (`dan-analyzer-design.md`, `skill-scorer-design.md`, older checklist entries) are legacy.
- The new calibration method is not decided yet.

## 2026-12-03: repository and mod id

- The old repository is now `bagelsssss/GeoDan-alpha` (kept as the history). `bagelsssss/GeoDan` is the new
  repository and starts from one commit.
- Everything is Claude's work from here on; the Codex workflows and coordination files were removed.
- The mod id is `bagelsssss.geodan` (was `local.geodan-tools`). Settings and recordings live in
  `geode/mods/bagelsssss.geodan/`, so the old `local.geodan-tools` folder is no longer read.

## 2026-12-03: hub layout

The Tools button is a debug option outside the hub window, at its bottom-left.
