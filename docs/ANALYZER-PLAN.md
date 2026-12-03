# Analyzer plan (2026-12-03, rewritten)

The analyzing part is rebuilt from scratch. It is **data-based, not video-based**. Nothing here is
built yet. Owner decisions behind it are in [`DECISIONS.md`](./DECISIONS.md).

## Rules

- No preset anchor levels. No fitting a level's score to a fixed value.
- Physics rate is **240 Hz**, fixed.
- Previous session data (made for the anchor workflow) is ignored. Do not use it for calibration or
  tests of the new analyzer.
- Difficulty comes from **frame windows, timings and endurance** (high CPS, stamina). Press counts alone
  are not an input.

## Why data and not video

A 60 fps video holds one image per four physics steps, so windows of two or three frames fall between
images; compression and the overlay add error. `states.csv` is also per captured frame (about 60 Hz).
The game already knows the hazards (`level_objects.csv`), the player's mode and speed, and can step the
player at the physics rate (trajectory predictor). Clearance and the real press window are computed
from that, not read from pixels.

## Data the analyzer reads (all text, no video)

1. **Level objects** (`level_objects.csv`, exists): hitboxes, hazard edges, object ids.
2. **Physics-step log** (new, `steps.csv`): one row per 240 Hz physics step: step index, time, per
   player x, y, y velocity, mode, speed, on-ground, dead, and the input state (held or not).
   Written by the recorder from a hook on the game's per-step update.
3. **Predicted paths** (`trajectory.csv`, exists): held and released paths from the trajectory
   predictor, used to find the true window at each hazard.

## What is measured

1. **Frame windows.** At each hazard the player must thread, the number of physics frames an input can
   land in and still survive, taken from the predictor's held and released paths (the range of press steps
   whose path clears). Narrow windows weigh far more than wide ones (power mean over hazards, k = 4 to
   start). Where the predictor has no model (a mode or a case it does not cover), the window is estimated
   as clearance divided by speed, and the result is marked estimated.
2. **Timings.** Gaps between required inputs, and how tightly each is placed inside its window. Dense
   rhythm with narrow windows is hard; the same rhythm with wide windows is not.
3. **Endurance.** CPS over sliding windows, time above a high-CPS threshold, and a stamina term that
   builds under dense input and recovers in gaps (the idea behind MinaCalc's stamina). Level length feeds
   this and the XL/XXL tags.

## Dan mapping

A fixed, documented monotone curve from the combined demand to the Dan scale (1.00 to 10.00, then 11.00
to 20.00). Constants are written down once and not fitted per level. The owner's own estimates serve as a
sanity table to look at, not calibration targets. I propose constants from window thresholds; the owner
adjusts them.

## Gmsd (skillsets, carries, Overall difficulty)

- `cli/gmsd_cli.cpp` outside the mod first (a prototype, to move into the mod later), built from the
  MinaCalc C++ (licence to re-check: MIT per the vendored Cargo files, no top-level LICENSE seen).
- Rows of (column bitmask, time) come from the step log's inputs. Encodings to compare: one column per
  player, columns by input type, columns by gamemode.
- Outputs: the overall rating (shown as "Overall difficulty"), skillset shares mapped to the 29 tags, and
  carries (share per gamemode, from the per-step mode).
- Gmsd never feeds the Dan value. A large disagreement is a flag, not an error.

## Where the video recorder stays

Memory levels (what the player can see) and preview or debugging by eye. It is not an analysis input.
The simulator and macro bot belong to the level recorder stage; once a bot can play a level, a human run
is no longer needed.

## Order

1. Remove the anchors and their tests (`dan_mapping`, `difficulty_model`, `case_scorer`, the anchor parts
   of `dan_scorer`, `dan_cli`, `dan_analyzer_model`); the remaining suites stay green.
2. Physics-step log: portable writer and reader with tests, then the mod hook (cannot be compiled here;
   marked fixed-untested until built on the owner's PC). **Status:** the portable part is done and tested
   (`core/step_log.hpp`, `tests/test_step_log.cpp`); the mod hook is written and waits for the owner's build.
3. Window, timing and endurance measures as portable headers, tested on synthetic step logs (the cube
   test level, `docs/cube-test-level.md`, has known windows).
4. New Dan scorer on those measures, fixed curve, `dan_cli` rewritten.
5. Gmsd CLI, encoding comparison, then skillsets and carries.
6. Hub shows a result and the Analyze button is enabled.

## Open

- Hook point for 240 Hz sampling when the game runs a different tick rate or timewarp: log the step's
  real dt and verify on the PC.
- The I/I Analyzer's role is replaced by step 3. The image parser and the video-based I/I code stay
  until step 3 is done, then are removed or kept only for memory levels.
